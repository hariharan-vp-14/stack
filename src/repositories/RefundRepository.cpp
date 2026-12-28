#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/RefundRepository.h"

#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

RefundRepository::RefundRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> RefundRepository::createRefund(
    int originalPaymentId,
    const QString& referenceNumber,
    qlonglong amountMinor,
    const QString& refundMethod,
    const QString& status,
    const QString& reason,
    const QString& refundDate,
    const QString& notes,
    int createdBy)
{
    if (originalPaymentId <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Original payment ID must be greater than zero."));
    }
    if (referenceNumber.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund reference number is required."));
    }
    if (amountMinor <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund amount must be greater than zero."));
    }
    QString error;
    if (!validateMethod(refundMethod, error) ||
        !validateStatus(status, error)) {
        return RepositoryResult<int>::failureResult(error);
    }
    if (reason.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund reason is required."));
    }
    if (refundDate.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund date is required."));
    }
    if (createdBy <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Created-by user ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }

    QSqlQuery payment(database);
    payment.prepare(QStringLiteral(
        "SELECT status, amount_minor FROM payments "
        "WHERE id=:id LIMIT 1;"));
    payment.bindValue(QStringLiteral(":id"), originalPaymentId);
    if (!payment.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to validate original payment: %1")
                .arg(payment.lastError().text()));
    }
    if (!payment.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("The original payment does not exist."));
    }
    if (payment.value(0).toString() != QStringLiteral("COMPLETED")) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Refund requires a completed payment."));
    }

    QSqlQuery user(database);
    user.prepare(QStringLiteral(
        "SELECT 1 FROM users WHERE id=:id AND is_active=1 LIMIT 1;"));
    user.bindValue(QStringLiteral(":id"), createdBy);
    if (!user.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to validate user: %1")
                .arg(user.lastError().text()));
    }
    if (!user.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("The referenced user does not exist."));
    }

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to start refund transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO refunds("
        "original_payment_id, reference_number, amount_minor, "
        "refund_method, status, reason, refund_date, notes, created_by"
        ") VALUES("
        ":original_payment_id, :reference_number, :amount_minor, "
        ":refund_method, :status, :reason, :refund_date, :notes, :created_by"
        ");"));
    query.bindValue(QStringLiteral(":original_payment_id"), originalPaymentId);
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":amount_minor"), amountMinor);
    query.bindValue(QStringLiteral(":refund_method"), refundMethod.trimmed().toUpper());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":reason"), reason.trimmed());
    query.bindValue(QStringLiteral(":refund_date"), refundDate.trimmed());
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    if (!query.exec()) {
        QString operationError =
            QStringLiteral("Failed to create refund: %1")
                .arg(query.lastError().text());
        if (query.lastError().text().contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("A refund with that reference number already exists.");
        }
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database, operationError));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit refund transaction.")));
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Refund> RefundRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Refund>::failureResult(
            QStringLiteral("Refund ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Refund>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, original_payment_id, reference_number, amount_minor, "
        "refund_method, status, reason, refund_date, notes, "
        "created_by, created_at "
        "FROM refunds WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Refund>::failureResult(
            QStringLiteral("Failed to retrieve refund: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Refund>::failureResult(
            QStringLiteral("Refund was not found."));
    }
    return RepositoryResult<Refund>::successResult(refundFromQuery(query));
}

RepositoryResult<std::vector<Refund>> RefundRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, original_payment_id, reference_number, amount_minor, "
            "refund_method, status, reason, refund_date, notes, "
            "created_by, created_at "
            "FROM refunds ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Failed to retrieve refunds: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Refund> refunds;
    while (query.next()) refunds.push_back(refundFromQuery(query));
    return RepositoryResult<std::vector<Refund>>::successResult(
        std::move(refunds));
}

RepositoryResult<std::vector<Refund>> RefundRepository::findByPaymentId(
    int originalPaymentId) const
{
    if (originalPaymentId <= 0) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Original payment ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, original_payment_id, reference_number, amount_minor, "
        "refund_method, status, reason, refund_date, notes, "
        "created_by, created_at "
        "FROM refunds "
        "WHERE original_payment_id=:original_payment_id "
        "ORDER BY id ASC;"));
    query.bindValue(
        QStringLiteral(":original_payment_id"),
        originalPaymentId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Failed to retrieve refunds: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Refund> refunds;
    while (query.next()) refunds.push_back(refundFromQuery(query));
    return RepositoryResult<std::vector<Refund>>::successResult(
        std::move(refunds));
}

RepositoryResult<std::vector<Refund>> RefundRepository::findByStatus(
    const QString& status) const
{
    QString error;
    if (!validateStatus(status, error)) {
        return RepositoryResult<std::vector<Refund>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, original_payment_id, reference_number, amount_minor, "
        "refund_method, status, reason, refund_date, notes, "
        "created_by, created_at "
        "FROM refunds WHERE status=:status ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Refund>>::failureResult(
            QStringLiteral("Failed to retrieve refunds: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Refund> refunds;
    while (query.next()) refunds.push_back(refundFromQuery(query));
    return RepositoryResult<std::vector<Refund>>::successResult(
        std::move(refunds));
}

RepositoryResult<void> RefundRepository::updateRefund(
    int id,
    int originalPaymentId,
    const QString& referenceNumber,
    qlonglong amountMinor,
    const QString& refundMethod,
    const QString& status,
    const QString& reason,
    const QString& refundDate,
    const QString& notes)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund ID must be greater than zero."));
    }
    if (originalPaymentId <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Original payment ID must be greater than zero."));
    }
    if (referenceNumber.trimmed().isEmpty() ||
        reason.trimmed().isEmpty() ||
        refundDate.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund reference, reason, and date are required."));
    }
    if (amountMinor <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund amount must be greater than zero."));
    }
    QString error;
    if (!validateMethod(refundMethod, error) ||
        !validateStatus(status, error)) {
        return RepositoryResult<void>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery payment(database);
    payment.prepare(QStringLiteral(
        "SELECT status FROM payments WHERE id=:id LIMIT 1;"));
    payment.bindValue(QStringLiteral(":id"), originalPaymentId);
    if (!payment.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to validate original payment: %1")
                .arg(payment.lastError().text()));
    }
    if (!payment.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("The original payment does not exist."));
    }
    if (payment.value(0).toString() != QStringLiteral("COMPLETED")) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund requires a completed payment."));
    }
    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start refund update transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE refunds SET "
        "original_payment_id=:original_payment_id, "
        "reference_number=:reference_number, amount_minor=:amount_minor, "
        "refund_method=:refund_method, status=:status, reason=:reason, "
        "refund_date=:refund_date, notes=:notes "
        "WHERE id=:id;"));
    query.bindValue(
        QStringLiteral(":original_payment_id"),
        originalPaymentId);
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":amount_minor"), amountMinor);
    query.bindValue(QStringLiteral(":refund_method"), refundMethod.trimmed().toUpper());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":reason"), reason.trimmed());
    query.bindValue(QStringLiteral(":refund_date"), refundDate.trimmed());
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        QString operationError =
            QStringLiteral("Failed to update refund: %1")
                .arg(query.lastError().text());
        if (query.lastError().text().contains(
                QStringLiteral("finalized refund"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("Finalized refund records cannot be modified.");
        } else if (query.lastError().text().contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("A refund with that reference number already exists.");
        }
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database, operationError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Refund was not found.")));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit refund update transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> RefundRepository::deleteRefund(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM refunds WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete refund: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Refund was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> RefundRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Refund ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Refund repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM refunds WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check refund: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

QString RefundRepository::rollbackFailure(
    QSqlDatabase& database,
    const QString& operationError) const
{
    QString rollbackError;
    if (!rollbackRepositorySavepoint(database, rollbackError)) {
        return QStringLiteral("%1 Rollback failed: %2")
            .arg(operationError, rollbackError);
    }
    return operationError;
}

bool RefundRepository::validateMethod(
    const QString& method,
    QString& error) const
{
    const QString normalized = method.trimmed().toUpper();
    if (normalized != QStringLiteral("CASH") &&
        normalized != QStringLiteral("CARD") &&
        normalized != QStringLiteral("BANK_TRANSFER") &&
        normalized != QStringLiteral("OTHER")) {
        error = QStringLiteral(
            "Refund method must be CASH, CARD, BANK_TRANSFER, or OTHER.");
        return false;
    }
    return true;
}

bool RefundRepository::validateStatus(
    const QString& status,
    QString& error) const
{
    const QString normalized = status.trimmed().toUpper();
    if (normalized != QStringLiteral("PENDING") &&
        normalized != QStringLiteral("COMPLETED") &&
        normalized != QStringLiteral("FAILED")) {
        error = QStringLiteral(
            "Refund status must be PENDING, COMPLETED, or FAILED.");
        return false;
    }
    return true;
}

Refund RefundRepository::refundFromQuery(
    const QSqlQuery& query) const
{
    return Refund(
        query.value(0).toInt(),
        query.value(1).toInt(),
        query.value(2).toString(),
        query.value(3).toLongLong(),
        query.value(4).toString(),
        query.value(5).toString(),
        query.value(6).toString(),
        query.value(7).toString(),
        query.value(8).isNull() ? QString() : query.value(8).toString(),
        query.value(9).toInt(),
        query.value(10).toString());
}

} // namespace smartstock
