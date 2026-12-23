#pragma once

#include "smartstock/models/Payment.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class PaymentRepository
{
public:
    explicit PaymentRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createPayment(
        int saleId,
        int purchaseId,
        const QString& referenceNumber,
        qlonglong amountMinor,
        const QString& paymentMethod,
        const QString& status,
        const QString& paymentDate,
        const QString& transactionReference,
        const QString& notes,
        int createdBy);
    [[nodiscard]] RepositoryResult<Payment> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Payment>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Payment>> findBySaleId(
        int saleId) const;
    [[nodiscard]] RepositoryResult<std::vector<Payment>> findByPurchaseId(
        int purchaseId) const;
    [[nodiscard]] RepositoryResult<std::vector<Payment>> findByStatus(
        const QString& status) const;
    [[nodiscard]] RepositoryResult<void> updatePayment(
        int id,
        int saleId,
        int purchaseId,
        const QString& referenceNumber,
        qlonglong amountMinor,
        const QString& paymentMethod,
        const QString& status,
        const QString& paymentDate,
        const QString& transactionReference,
        const QString& notes);
    [[nodiscard]] RepositoryResult<void> deletePayment(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;

private:
    [[nodiscard]] QString rollbackFailure(
        QSqlDatabase& database,
        const QString& operationError) const;
    [[nodiscard]] bool validateMethod(
        const QString& method,
        QString& error) const;
    [[nodiscard]] bool validateStatus(
        const QString& status,
        QString& error) const;
    [[nodiscard]] Payment paymentFromQuery(const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
