#pragma once
#include "smartstock/repositories/RepositoryResult.h"
#include <QList>

namespace smartstock {
class AuthorizationService;
struct CreditLine { int invoiceItemId=0; int quantity=0; };
class DocumentService
{
public:
    explicit DocumentService(AuthorizationService& authorization);
    [[nodiscard]] RepositoryResult<int> issueInvoice(int saleId, const QString& number,
        const QString& issueDate, const QString& dueDate, const QString& notes, int userId) const;
    [[nodiscard]] RepositoryResult<int> creditEntireInvoice(int invoiceId, const QString& number,
        const QString& date, const QString& reason, int userId) const;
    [[nodiscard]] RepositoryResult<int> creditItems(int invoiceId,const QString& number,const QString& date,
        const QString& reason,int userId,const QList<CreditLine>& lines) const;
    [[nodiscard]] RepositoryResult<void> voidCreditNote(int id, int userId) const;
    [[nodiscard]] RepositoryResult<int> recordPayment(int saleId,int purchaseId,const QString& reference,
        qlonglong amount,const QString& method,const QString& date,const QString& notes,int userId) const;
    [[nodiscard]] RepositoryResult<int> recordRefund(int paymentId,const QString& reference,
        qlonglong amount,const QString& method,const QString& reason,const QString& date,int userId) const;
private:
    AuthorizationService& m_authorization;
};
}
