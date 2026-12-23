#pragma once

#include "smartstock/models/Refund.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class RefundRepository
{
public:
    explicit RefundRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createRefund(
        int originalPaymentId,
        const QString& referenceNumber,
        qlonglong amountMinor,
        const QString& refundMethod,
        const QString& status,
        const QString& reason,
        const QString& refundDate,
        const QString& notes,
        int createdBy);
    [[nodiscard]] RepositoryResult<Refund> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Refund>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Refund>> findByPaymentId(
        int originalPaymentId) const;
    [[nodiscard]] RepositoryResult<std::vector<Refund>> findByStatus(
        const QString& status) const;
    [[nodiscard]] RepositoryResult<void> updateRefund(
        int id,
        int originalPaymentId,
        const QString& referenceNumber,
        qlonglong amountMinor,
        const QString& refundMethod,
        const QString& status,
        const QString& reason,
        const QString& refundDate,
        const QString& notes);
    [[nodiscard]] RepositoryResult<void> deleteRefund(int id);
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
    [[nodiscard]] Refund refundFromQuery(const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
