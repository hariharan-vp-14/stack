#include "smartstock/services/TradeService.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/services/AuthorizationService.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <limits>

namespace smartstock {
TradeService::TradeService(AuthorizationService& authorization)
    : m_authorization(authorization)
{
}

RepositoryResult<int> TradeService::postSale(const QString& ref, int party, int user,
    const QString& date, const QList<TradeLine>& lines, const QString& notes) const
{
    return post(false,ref,party,user,date,lines,notes);
}
RepositoryResult<int> TradeService::receivePurchase(const QString& ref, int party, int user,
    const QString& date, const QList<TradeLine>& lines, const QString& notes) const
{
    return post(true,ref,party,user,date,lines,notes);
}
RepositoryResult<int> TradeService::post(bool purchase, const QString& ref, int party,
    int user, const QString& date, const QList<TradeLine>& lines, const QString& notes) const
{
    using Result = RepositoryResult<int>;
    const auto actorAuthorization = m_authorization.requireActor(user);
    if (!actorAuthorization.success) {
        return Result::failureResult(actorAuthorization.error);
    }
    if (purchase) {
        const auto administrator = m_authorization.requireAdministrator();
        if (!administrator.success) {
            return Result::failureResult(administrator.error);
        }
    }
    if (lines.isEmpty()) return Result::failureResult(QStringLiteral("Add at least one item."));
    constexpr auto limit = std::numeric_limits<qlonglong>::max();
    qlonglong subtotal=0, tax=0;
    for (const auto& line : lines) {
        if (line.productId<=0 || line.quantity<=0 || line.unitPriceMinor<0 ||
            line.taxBasisPoints<0 || line.taxBasisPoints>10000 || line.discountMinor<0 ||
            line.unitPriceMinor>limit/line.quantity)
            return Result::failureResult(QStringLiteral("Invalid item values."));
        const qlonglong gross=line.unitPriceMinor*line.quantity;
        if (line.discountMinor>gross) return Result::failureResult(QStringLiteral("Discount exceeds item value."));
        const qlonglong net=gross-line.discountMinor;
        // Round each line's tax to the nearest minor unit, half up.
        const qlonglong lineTax=(net/10000)*line.taxBasisPoints +
            ((net%10000)*line.taxBasisPoints+5000)/10000;
        if (subtotal>limit-net || tax>limit-lineTax)
            return Result::failureResult(QStringLiteral("Document total is too large."));
        subtotal+=net; tax+=lineTax;
    }
    if (subtotal>limit-tax) return Result::failureResult(QStringLiteral("Document total is too large."));
    QSqlDatabase db=QSqlDatabase::database(QStringLiteral("smartstock"),false);
    if (!db.isOpen() || !db.transaction())
        return Result::failureResult(QStringLiteral("Unable to start document transaction."));
    auto fail=[&db](const QString& error) {
        if (!db.rollback()) return Result::failureResult(error+QStringLiteral(" Rollback failed: %1").arg(db.lastError().text()));
        return Result::failureResult(error);
    };
    for (const auto& line : lines) {
        const auto product=ProductRepository().findById(line.productId);
        if (!product.success) return fail(product.error);
        if (!product.value.isActive()) return fail(QStringLiteral("Inactive products cannot be used."));
    }
    SalesRepository sales;
    PurchaseRepository purchases;
    auto created=purchase
        ? purchases.createPurchase(party,ref,user,date,QStringLiteral("DRAFT"),0,0,0,0,notes)
        : sales.createSale(ref,party,user,date,QStringLiteral("DRAFT"),0,0,0,0,notes);
    if (!created.success) return fail(created.error);
    for (const auto& line : lines) {
        auto added=purchase
            ? purchases.addPurchaseItem(created.value,line.productId,line.quantity,line.unitPriceMinor,line.taxBasisPoints,line.discountMinor)
            : sales.addSaleItem(created.value,line.productId,line.quantity,line.unitPriceMinor,line.taxBasisPoints,line.discountMinor);
        if (!added.success) return fail(added.error);
    }
    auto posted=purchase
        ? purchases.updatePurchase(created.value,party,ref,date,QStringLiteral("RECEIVED"),subtotal,tax,0,subtotal+tax,notes)
        : sales.updateSale(created.value,ref,party,date,QStringLiteral("COMPLETED"),subtotal,tax,0,subtotal+tax,notes);
    if (!posted.success) return fail(posted.error);
    const auto audit=AuditRepository().append(user,purchase?QStringLiteral("RECEIVE"):QStringLiteral("COMPLETE"),purchase?QStringLiteral("PURCHASE"):QStringLiteral("SALE"),created.value);
    if (!audit.success) return fail(audit.error);
    if (!db.commit()) return fail(QStringLiteral("Unable to commit document: %1").arg(db.lastError().text()));
    return created;
}
}
