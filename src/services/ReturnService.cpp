#include "smartstock/services/ReturnService.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/SalesReturnRepository.h"
#include "smartstock/repositories/PurchaseReturnRepository.h"
#include "smartstock/services/AuthorizationService.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QSet>
#include <limits>

namespace smartstock {
namespace {
struct Original { int id, quantity; qlonglong price; int rate; qlonglong discount; };
struct Calculated { int id, quantity; qlonglong price; int rate; qlonglong discount; };
}

ReturnService::ReturnService(AuthorizationService& authorization)
    : m_authorization(authorization)
{
}

RepositoryResult<int> ReturnService::complete(bool purchase,int sourceId,int userId,
    const QString& ref,const QString& date,const QString& reason,const QList<ReturnLine>& lines) const
{
    using R=RepositoryResult<int>;
    const auto actorAuthorization = m_authorization.requireActor(userId);
    if (!actorAuthorization.success) {
        return R::failureResult(actorAuthorization.error);
    }
    if (purchase) {
        const auto administrator = m_authorization.requireAdministrator();
        if (!administrator.success) {
            return R::failureResult(administrator.error);
        }
    }
    if (lines.isEmpty() || reason.trimmed().isEmpty()) return R::failureResult(QStringLiteral("Items and a reason are required."));
    QSqlDatabase db=QSqlDatabase::database(QStringLiteral("smartstock"),false);
    if (!db.isOpen() || !db.transaction()) return R::failureResult(QStringLiteral("Cannot start return transaction."));
    auto fail=[&db](QString error) {
        if (!db.rollback()) error+=QStringLiteral(" Rollback failed: %1").arg(db.lastError().text());
        return R::failureResult(error);
    };
    QList<Original> original;
    int party=0;
    qlonglong sourceSubtotal=0,sourceTax=0,sourceDiscount=0;
    if (purchase) {
        auto p=PurchaseRepository().findById(sourceId);
        if (!p.success) return fail(p.error);
        if (p.value.status()!=QStringLiteral("RECEIVED")) return fail(QStringLiteral("Select a received purchase."));
        party=p.value.supplierId(); sourceSubtotal=p.value.subtotalMinor();
        sourceTax=p.value.taxMinor(); sourceDiscount=p.value.discountMinor();
        auto items=PurchaseRepository().findItemsByPurchaseId(sourceId);
        if (!items.success) return fail(items.error);
        for (const auto& i:items.value) original.append({i.id(),i.quantity(),i.unitPurchasePriceMinor(),i.taxRateBasisPoints(),i.discountMinor()});
    } else {
        auto s=SalesRepository().findById(sourceId);
        if (!s.success) return fail(s.error);
        if (s.value.status()!=QStringLiteral("COMPLETED")) return fail(QStringLiteral("Select a completed sale."));
        party=s.value.customerId(); sourceSubtotal=s.value.subtotalMinor();
        sourceTax=s.value.taxMinor(); sourceDiscount=s.value.discountMinor();
        auto items=SalesRepository().findItemsBySaleId(sourceId);
        if (!items.success) return fail(items.error);
        for (const auto& i:items.value) original.append({i.id(),i.quantity(),i.unitSellingPriceMinor(),i.taxRateBasisPoints(),i.discountMinor()});
    }
    // Header-level adjustments need an explicit allocation policy before partial returns can be priced.
    if (sourceDiscount!=0) return fail(QStringLiteral("This document has a header discount. Its return requires manual allocation."));
    constexpr auto max=std::numeric_limits<qlonglong>::max();
    qlonglong originalSubtotal=0,originalTax=0;
    for (const auto& item:original) {
        if (item.quantity<=0 || item.price<0 || item.price>max/item.quantity || item.discount<0 ||
            item.rate<0 || item.rate>10000 || item.discount>item.price*item.quantity)
            return fail(QStringLiteral("The original document has invalid item values."));
        const qlonglong net=item.price*item.quantity-item.discount;
        const qlonglong tax=(net/10000)*item.rate+((net%10000)*item.rate+5000)/10000;
        if (originalSubtotal>max-net || originalTax>max-tax)
            return fail(QStringLiteral("The original document is too large."));
        originalSubtotal+=net; originalTax+=tax;
    }
    if (originalSubtotal!=sourceSubtotal || originalTax!=sourceTax)
        return fail(QStringLiteral("The original document totals require manual allocation before returning items."));
    QList<Calculated> calculated;
    QSet<int> seen;
    qlonglong subtotal=0,tax=0;
    for (const auto& line:lines) {
        if (seen.contains(line.sourceItemId)) return fail(QStringLiteral("An item was selected twice."));
        seen.insert(line.sourceItemId);
        Original item{}; bool found=false;
        for (const auto& o:original) if (o.id==line.sourceItemId) { item=o; found=true; break; }
        if (!found || line.quantity<=0 || line.quantity>item.quantity || item.price<0 ||
            item.price>max/line.quantity || item.rate<0 || item.rate>10000)
            return fail(QStringLiteral("Invalid return quantity or item."));
        const qlonglong discount=(item.discount/item.quantity)*line.quantity+
            (item.discount%item.quantity)*line.quantity/item.quantity;
        const qlonglong net=item.price*line.quantity-discount;
        const qlonglong lineTax=(net/10000)*item.rate+((net%10000)*item.rate+5000)/10000;
        if (net<0 || subtotal>max-net || tax>max-lineTax) return fail(QStringLiteral("Return total is too large."));
        subtotal+=net; tax+=lineTax;
        calculated.append({item.id,line.quantity,item.price,item.rate,discount});
    }
    if (subtotal>max-tax) return fail(QStringLiteral("Return total is too large."));
    SalesReturnRepository sales;
    PurchaseReturnRepository purchases;
    auto created=purchase
        ? purchases.createPurchaseReturn(ref,sourceId,userId,date,QStringLiteral("DRAFT"),0,0,0,0,reason,{})
        : sales.createSalesReturn(ref,sourceId,userId,date,{},QStringLiteral("DRAFT"),0,0,0,0,reason,{});
    if (!created.success) return fail(created.error);
    for (const auto& i:calculated) {
        auto added=purchase
            ? purchases.addPurchaseReturnItem(created.value,i.id,i.quantity,i.price,i.rate,i.discount)
            : sales.addSalesReturnItem(created.value,i.id,i.quantity,i.price,i.rate,i.discount);
        if (!added.success) return fail(added.error);
    }
    auto completed=purchase
        ? purchases.updatePurchaseReturn(created.value,ref,party,date,QStringLiteral("COMPLETED"),subtotal,tax,0,subtotal+tax,reason,{})
        : sales.updateSalesReturn(created.value,ref,party,date,{},QStringLiteral("COMPLETED"),subtotal,tax,0,subtotal+tax,reason,{});
    if (!completed.success) return fail(completed.error);
    const auto audit=AuditRepository().append(userId,QStringLiteral("COMPLETE"),purchase?QStringLiteral("PURCHASE_RETURN"):QStringLiteral("SALES_RETURN"),created.value);
    if (!audit.success) return fail(audit.error);
    if (!db.commit()) return fail(QStringLiteral("Cannot commit return: %1").arg(db.lastError().text()));
    return created;
}
}
