#include <limits>
#include <QSet>
#include "smartstock/services/DocumentService.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include "smartstock/repositories/CreditNoteRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/repositories/PaymentRepository.h"
#include "smartstock/repositories/RefundRepository.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/services/AuthorizationService.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace smartstock {
namespace {
RepositoryResult<void> authorizeCreditOperation(
    const AuthorizationService& authorization,
    int actorId)
{
    using R = RepositoryResult<void>;
    if (actorId <= 0) {
        return R::failureResult(QStringLiteral("A valid credit-note actor is required."));
    }
    const auto actor = authorization.requireActor(actorId);
    if (!actor.success) {
        return actor;
    }
    return authorization.requireAdministrator();
}

template<class Work>
RepositoryResult<int> atomicDocument(Work work)
{
    using R=RepositoryResult<int>;
    QSqlDatabase db=QSqlDatabase::database(QStringLiteral("smartstock"),false);
    if (!db.isOpen() || !db.transaction()) return R::failureResult(QStringLiteral("Cannot start document transaction."));
    R result=work();
    if (result.success && db.commit()) return result;
    QString error=result.success ? QStringLiteral("Cannot commit document: %1").arg(db.lastError().text()) : result.error;
    if (!db.rollback()) error+=QStringLiteral(" Rollback failed: %1").arg(db.lastError().text());
    return R::failureResult(error);
}
RepositoryResult<int> audited(RepositoryResult<int> result,int user,const QString& action,const QString& entity)
{
    if (!result.success) return result;
    const auto audit=AuditRepository().append(user,action,entity,result.value);
    return audit.success ? result : RepositoryResult<int>::failureResult(audit.error);
}
}

DocumentService::DocumentService(AuthorizationService& authorization)
    : m_authorization(authorization)
{
}

RepositoryResult<int> DocumentService::issueInvoice(int saleId,const QString& number,
    const QString& date,const QString& due,const QString& notes,int userId) const
{
    const auto actorAuthorization = m_authorization.requireActor(userId);
    if (!actorAuthorization.success) {
        return RepositoryResult<int>::failureResult(actorAuthorization.error);
    }
    return atomicDocument([&]() -> RepositoryResult<int> {
        using R=RepositoryResult<int>;
        const auto sale=SalesRepository().findById(saleId);
        if (!sale.success) return R::failureResult(sale.error);
        const auto& s=sale.value;
        if (s.status()!=QStringLiteral("COMPLETED")) return R::failureResult(QStringLiteral("Select a completed sale."));
        const auto items=SalesRepository().findItemsBySaleId(saleId);
        if (!items.success) return R::failureResult(items.error);
        InvoiceRepository invoices;
        auto created=invoices.createInvoice(number,saleId,date,due,QStringLiteral("DRAFT"),
            s.subtotalMinor(),s.taxMinor(),s.discountMinor(),s.totalMinor(),notes);
        if (!created.success) return created;
        for (const auto& item : items.value) {
            const auto product=ProductRepository().findById(item.productId());
            if (!product.success) return R::failureResult(product.error);
            const auto added=invoices.addInvoiceItem(created.value,item.id(),item.productId(),product.value.name(),
                item.quantity(),item.unitSellingPriceMinor(),item.taxRateBasisPoints(),item.discountMinor());
            if (!added.success) return R::failureResult(added.error);
        }
        const auto issued=invoices.updateInvoice(created.value,number,s.customerId(),date,due,QStringLiteral("ISSUED"),
            s.subtotalMinor(),s.taxMinor(),s.discountMinor(),s.totalMinor(),notes);
        if (!issued.success) return R::failureResult(issued.error);
        return audited(created,userId,QStringLiteral("ISSUE"),QStringLiteral("INVOICE"));
    });
}
RepositoryResult<int> DocumentService::creditEntireInvoice(int id,const QString& number,
    const QString& date,const QString& reason,int userId) const
{
    const auto authorization = authorizeCreditOperation(m_authorization, userId);
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(authorization.error);
    }
    return atomicDocument([&]() -> RepositoryResult<int> {
        using R=RepositoryResult<int>;
        constexpr qlonglong max = std::numeric_limits<qlonglong>::max();
        const auto invoice=InvoiceRepository().findById(id);
        if (!invoice.success) return R::failureResult(invoice.error);
        const auto& i=invoice.value;
        if (i.status()==QStringLiteral("DRAFT") || i.status()==QStringLiteral("VOIDED") || i.status()==QStringLiteral("CANCELLED"))
            return R::failureResult(QStringLiteral("Select a finalized invoice."));
        const auto items=InvoiceRepository().findItemsByInvoiceId(id);
        if (!items.success) return R::failureResult(items.error);
        CreditNoteRepository credits(m_authorization);
        const auto created=credits.createCreditNote(number,id,i.customerId(),0,0,date,QStringLiteral("DRAFT"),
            i.subtotalMinor(),i.taxMinor(),i.discountMinor(),i.totalMinor(),reason,{},userId);
        if (!created.success) return created;
        for (const auto& item : items.value) {
            if (item.quantity() <= 0 ||
                item.unitSellingPriceMinor() < 0 ||
                item.unitSellingPriceMinor() > max / item.quantity() ||
                item.discountMinor() < 0 ||
                item.discountMinor() >
                    item.unitSellingPriceMinor() * item.quantity() ||
                item.taxRateBasisPoints() < 0 ||
                item.taxRateBasisPoints() > 10000) {
                return R::failureResult(
                    QStringLiteral("Invalid original invoice item."));
            }
            QSqlDatabase db =
                QSqlDatabase::database(QStringLiteral("smartstock"), false);
            QSqlQuery credited(db);
            credited.prepare(QStringLiteral(
                "SELECT COALESCE(SUM(cni.quantity),0) "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cni.invoice_item_id=:invoice_item_id "
                "AND cn.status='ISSUED';"));
            credited.bindValue(
                QStringLiteral(":invoice_item_id"),
                item.id());
            if (!credited.exec() || !credited.next()) {
                return R::failureResult(
                    QStringLiteral("Unable to verify credited quantity."));
            }
            bool quantityOk = false;
            const qlonglong activeCredited =
                credited.value(0).toLongLong(&quantityOk);
            if (!quantityOk || activeCredited < 0 ||
                activeCredited > item.quantity() || activeCredited != 0) {
                return R::failureResult(
                    QStringLiteral(
                        "Credit quantity exceeds the remaining "
                        "creditable quantity."));
            }
            const auto added=credits.addCreditNoteItem(created.value,item.id(),item.productId(),item.productDescription(),
                item.quantity(),item.unitSellingPriceMinor(),item.taxRateBasisPoints(),item.discountMinor());
            if (!added.success) return R::failureResult(added.error);
        }
        const auto issued=credits.issueCreditNote(created.value);
        if (!issued.success) return R::failureResult(issued.error);
        return audited(created,userId,QStringLiteral("ISSUE"),QStringLiteral("CREDIT_NOTE"));
    });
}
RepositoryResult<void> DocumentService::voidCreditNote(int id,int userId) const
{
    const auto authorization = authorizeCreditOperation(m_authorization, userId);
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(authorization.error);
    }
    auto result=atomicDocument([&]() -> RepositoryResult<int> {
        auto repo=CreditNoteRepository(m_authorization);
        const auto found=repo.findById(id);
        if (!found.success) return RepositoryResult<int>::failureResult(found.error);
        const auto& n=found.value;
        auto changed=repo.updateCreditNote(id,n.creditNoteNumber(),n.invoiceId(),n.customerId(),n.saleReturnId(),n.refundId(),
            n.issueDate(),QStringLiteral("VOIDED"),n.subtotalMinor(),n.taxMinor(),n.discountMinor(),n.amountMinor(),n.reason(),n.notes());
        if (!changed.success) return RepositoryResult<int>::failureResult(changed.error);
        return audited(RepositoryResult<int>::successResult(id),userId,QStringLiteral("VOID"),QStringLiteral("CREDIT_NOTE"));
    });
    return result.success ? RepositoryResult<void>::successResult() : RepositoryResult<void>::failureResult(result.error);
}
RepositoryResult<int> DocumentService::recordPayment(int sale,int purchase,const QString& ref,
    qlonglong amount,const QString& method,const QString& date,const QString& notes,int user) const
{
    const auto actorAuthorization = m_authorization.requireActor(user);
    if (!actorAuthorization.success) {
        return RepositoryResult<int>::failureResult(actorAuthorization.error);
    }
    if (purchase > 0) {
        const auto administrator = m_authorization.requireAdministrator();
        if (!administrator.success) {
            return RepositoryResult<int>::failureResult(administrator.error);
        }
    }
    return atomicDocument([&]() -> RepositoryResult<int> {
        return audited(PaymentRepository().createPayment(sale,purchase,ref,amount,method,QStringLiteral("COMPLETED"),date,{},notes,user),
            user,QStringLiteral("RECORD"),QStringLiteral("PAYMENT"));
    });
}
RepositoryResult<int> DocumentService::recordRefund(int payment,const QString& ref,qlonglong amount,
    const QString& method,const QString& reason,const QString& date,int user) const
{
    const auto actorAuthorization = m_authorization.requireActor(user);
    if (!actorAuthorization.success) {
        return RepositoryResult<int>::failureResult(actorAuthorization.error);
    }
    const auto administrator = m_authorization.requireAdministrator();
    if (!administrator.success) {
        return RepositoryResult<int>::failureResult(administrator.error);
    }
    return atomicDocument([&]() -> RepositoryResult<int> {
        return audited(RefundRepository().createRefund(payment,ref,amount,method,QStringLiteral("COMPLETED"),reason,date,{},user),
            user,QStringLiteral("RECORD"),QStringLiteral("REFUND"));
    });
}

RepositoryResult<int> DocumentService::creditItems(int id,const QString& number,const QString& date,
    const QString& reason,int user,const QList<CreditLine>& lines) const
{
    const auto authorization = authorizeCreditOperation(m_authorization, user);
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(authorization.error);
    }
    return atomicDocument([&]() -> RepositoryResult<int> {
        using R=RepositoryResult<int>;
        if (lines.isEmpty()) return R::failureResult(QStringLiteral("Select at least one invoice item."));
        const auto found=InvoiceRepository().findById(id);
        if (!found.success) return R::failureResult(found.error);
        const auto& inv=found.value;
        if (inv.status()==QStringLiteral("DRAFT") || inv.status()==QStringLiteral("VOIDED") || inv.status()==QStringLiteral("CANCELLED"))
            return R::failureResult(QStringLiteral("Select a finalized invoice."));
        if (inv.discountMinor()!=0) return R::failureResult(QStringLiteral("This invoice has a header discount. Use full invoice credit."));
        auto items=InvoiceRepository().findItemsByInvoiceId(id);
        if (!items.success) return R::failureResult(items.error);
        constexpr auto max=std::numeric_limits<qlonglong>::max();
        qlonglong originalNet=0,originalTax=0,net=0,tax=0;
        struct Selected { InvoiceItem item; int quantity; qlonglong discount; };
        QList<Selected> selected;
        QSet<int> seen;
        for (const auto& item:items.value) {
            if (item.quantity()<=0 || item.unitSellingPriceMinor()<0 ||
                item.unitSellingPriceMinor()>max/item.quantity() || item.discountMinor()<0 ||
                item.discountMinor()>item.unitSellingPriceMinor()*item.quantity() ||
                item.taxRateBasisPoints()<0 || item.taxRateBasisPoints()>10000)
                return R::failureResult(QStringLiteral("Invalid original invoice item."));
            const qlonglong line=item.unitSellingPriceMinor()*item.quantity()-item.discountMinor();
            const qlonglong lineTax=(line/10000)*item.taxRateBasisPoints()+
                ((line%10000)*item.taxRateBasisPoints()+5000)/10000;
            if (originalNet>max-line || originalTax>max-lineTax) return R::failureResult(QStringLiteral("Invoice is too large."));
            originalNet+=line; originalTax+=lineTax;
        }
        if (originalNet!=inv.subtotalMinor() || originalTax!=inv.taxMinor())
            return R::failureResult(QStringLiteral("Invoice totals require manual allocation. Use full invoice credit."));
        for (const auto& line:lines) {
            if (seen.contains(line.invoiceItemId)) return R::failureResult(QStringLiteral("An item was selected twice."));
            seen.insert(line.invoiceItemId);
            bool matched=false;
            for (const auto& item:items.value) if (item.id()==line.invoiceItemId) {
                matched=true;
                if (line.quantity<=0 || line.quantity>item.quantity()) return R::failureResult(QStringLiteral("Invalid credit quantity."));
                QSqlDatabase db =
                    QSqlDatabase::database(QStringLiteral("smartstock"), false);
                QSqlQuery credited(db);
                credited.prepare(QStringLiteral(
                    "SELECT COALESCE(SUM(cni.quantity),0) "
                    "FROM credit_note_items cni "
                    "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                    "WHERE cni.invoice_item_id=:invoice_item_id "
                    "AND cn.status='ISSUED';"));
                credited.bindValue(
                    QStringLiteral(":invoice_item_id"),
                    item.id());
                if (!credited.exec() || !credited.next()) {
                    return R::failureResult(
                        QStringLiteral("Unable to verify credited quantity."));
                }
                bool quantityOk = false;
                const qlonglong activeCredited =
                    credited.value(0).toLongLong(&quantityOk);
                if (!quantityOk || activeCredited < 0 ||
                    activeCredited > item.quantity() ||
                    line.quantity > item.quantity() - activeCredited) {
                    return R::failureResult(
                        QStringLiteral(
                            "Credit quantity exceeds the remaining "
                            "creditable quantity."));
                }
                const qlonglong discount=(item.discountMinor()/item.quantity())*line.quantity+
                    (item.discountMinor()%item.quantity())*line.quantity/item.quantity();
                const qlonglong value=item.unitSellingPriceMinor()*line.quantity-discount;
                const qlonglong t=(value/10000)*item.taxRateBasisPoints()+
                    ((value%10000)*item.taxRateBasisPoints()+5000)/10000;
                if (net>max-value || tax>max-t) return R::failureResult(QStringLiteral("Credit total is too large."));
                net+=value; tax+=t; selected.append({item,line.quantity,discount});
                break;
            }
            if (!matched) return R::failureResult(QStringLiteral("Item does not belong to the invoice."));
        }
        if (net>max-tax) return R::failureResult(QStringLiteral("Credit total is too large."));
        CreditNoteRepository repo(m_authorization);
        auto created=repo.createCreditNote(number,id,inv.customerId(),0,0,date,QStringLiteral("DRAFT"),
            net,tax,0,net+tax,reason,{},user);
        if (!created.success) return created;
        for (const auto& line:selected) {
            const auto& i=line.item;
            auto added=repo.addCreditNoteItem(created.value,i.id(),i.productId(),i.productDescription(),
                line.quantity,i.unitSellingPriceMinor(),i.taxRateBasisPoints(),line.discount);
            if (!added.success) return R::failureResult(added.error);
        }
        const auto issued=repo.issueCreditNote(created.value);
        if (!issued.success) return R::failureResult(issued.error);
        return audited(created,user,QStringLiteral("ISSUE"),QStringLiteral("CREDIT_NOTE"));
    });
}

}