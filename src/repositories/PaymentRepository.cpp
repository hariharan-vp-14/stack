#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/PaymentRepository.h"

#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

PaymentRepository::PaymentRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> PaymentRepository::createPayment(
    int saleId,
    int purchaseId,
    const QString& referenceNumber,
    qlonglong amountMinor,
    const QString& paymentMethod,
    const QString& status,
    const QString& paymentDate,
    const QString& transactionReference,
    const QString& notes,
    int createdBy)
{
    if ((saleId == 0 && purchaseId == 0) ||
        (saleId != 0 && purchaseId != 0)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Exactly one of sale or purchase must be referenced."));
    }
    if (saleId < 0 || purchaseId < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Payment reference IDs cannot be negative."));
    }
    if (referenceNumber.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Payment reference number is required."));
    }
    if (amountMinor <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Payment amount must be greater than zero."));
    }
    QString error;
    if (!validateMethod(paymentMethod, error)) {
        return RepositoryResult<int>::failureResult(error);
    }
    if (!validateStatus(status, error)) {
        return RepositoryResult<int>::failureResult(error);
    }
    if (paymentDate.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Payment date is required."));
    }
    if (createdBy <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Created-by user ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }

    if (saleId != 0) {
        QSqlQuery sale(database);
        sale.prepare(QStringLiteral(
            "SELECT 1 FROM sales WHERE id=:id LIMIT 1;"));
        sale.bindValue(QStringLiteral(":id"), saleId);
        if (!sale.exec()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("Failed to validate sale: %1")
                    .arg(sale.lastError().text()));
        }
        if (!sale.next()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced sale does not exist."));
        }
    } else {
        QSqlQuery purchase(database);
        purchase.prepare(QStringLiteral(
            "SELECT 1 FROM purchases WHERE id=:id LIMIT 1;"));
        purchase.bindValue(QStringLiteral(":id"), purchaseId);
        if (!purchase.exec()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("Failed to validate purchase: %1")
                    .arg(purchase.lastError().text()));
        }
        if (!purchase.next()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced purchase does not exist."));
        }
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
            QStringLiteral("Failed to start payment transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO payments("
        "sale_id, purchase_id, reference_number, amount_minor, "
        "payment_method, status, payment_date, transaction_reference, "
        "notes, created_by"
        ") VALUES("
        ":sale_id, :purchase_id, :reference_number, :amount_minor, "
        ":payment_method, :status, :payment_date, :transaction_reference, "
        ":notes, :created_by"
        ");"));
    query.bindValue(
        QStringLiteral(":sale_id"),
        saleId == 0 ? QVariant() : QVariant(saleId));
    query.bindValue(
        QStringLiteral(":purchase_id"),
        purchaseId == 0 ? QVariant() : QVariant(purchaseId));
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":amount_minor"), amountMinor);
    query.bindValue(QStringLiteral(":payment_method"), paymentMethod.trimmed().toUpper());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":payment_date"), paymentDate.trimmed());
    query.bindValue(
        QStringLiteral(":transaction_reference"),
        transactionReference.trimmed().isEmpty()
            ? QVariant()
            : transactionReference.trimmed());
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    if (!query.exec()) {
        QString operationError =
            QStringLiteral("Failed to create payment: %1")
                .arg(query.lastError().text());
        if (query.lastError().text().contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("A payment with that reference number already exists.");
        }
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database, operationError));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit payment transaction.")));
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Payment> PaymentRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Payment>::failureResult(
            QStringLiteral("Payment ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Payment>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sale_id, purchase_id, reference_number, amount_minor, "
        "payment_method, status, payment_date, transaction_reference, "
        "notes, created_by, created_at, updated_at "
        "FROM payments WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Payment>::failureResult(
            QStringLiteral("Failed to retrieve payment: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Payment>::failureResult(
            QStringLiteral("Payment was not found."));
    }
    return RepositoryResult<Payment>::successResult(paymentFromQuery(query));
}

RepositoryResult<std::vector<Payment>> PaymentRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, sale_id, purchase_id, reference_number, amount_minor, "
            "payment_method, status, payment_date, transaction_reference, "
            "notes, created_by, created_at, updated_at "
            "FROM payments ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Failed to retrieve payments: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Payment> payments;
    while (query.next()) payments.push_back(paymentFromQuery(query));
    return RepositoryResult<std::vector<Payment>>::successResult(
        std::move(payments));
}

RepositoryResult<std::vector<Payment>> PaymentRepository::findBySaleId(
    int saleId) const
{
    if (saleId <= 0) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Sale ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sale_id, purchase_id, reference_number, amount_minor, "
        "payment_method, status, payment_date, transaction_reference, "
        "notes, created_by, created_at, updated_at "
        "FROM payments WHERE sale_id=:sale_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":sale_id"), saleId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Failed to retrieve payments: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Payment> payments;
    while (query.next()) payments.push_back(paymentFromQuery(query));
    return RepositoryResult<std::vector<Payment>>::successResult(
        std::move(payments));
}

RepositoryResult<std::vector<Payment>> PaymentRepository::findByPurchaseId(
    int purchaseId) const
{
    if (purchaseId <= 0) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Purchase ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sale_id, purchase_id, reference_number, amount_minor, "
        "payment_method, status, payment_date, transaction_reference, "
        "notes, created_by, created_at, updated_at "
        "FROM payments WHERE purchase_id=:purchase_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":purchase_id"), purchaseId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Failed to retrieve payments: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Payment> payments;
    while (query.next()) payments.push_back(paymentFromQuery(query));
    return RepositoryResult<std::vector<Payment>>::successResult(
        std::move(payments));
}

RepositoryResult<std::vector<Payment>> PaymentRepository::findByStatus(
    const QString& status) const
{
    QString error;
    if (!validateStatus(status, error)) {
        return RepositoryResult<std::vector<Payment>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sale_id, purchase_id, reference_number, amount_minor, "
        "payment_method, status, payment_date, transaction_reference, "
        "notes, created_by, created_at, updated_at "
        "FROM payments WHERE status=:status ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Payment>>::failureResult(
            QStringLiteral("Failed to retrieve payments: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Payment> payments;
    while (query.next()) payments.push_back(paymentFromQuery(query));
    return RepositoryResult<std::vector<Payment>>::successResult(
        std::move(payments));
}

RepositoryResult<void> PaymentRepository::updatePayment(
    int id,
    int saleId,
    int purchaseId,
    const QString& referenceNumber,
    qlonglong amountMinor,
    const QString& paymentMethod,
    const QString& status,
    const QString& paymentDate,
    const QString& transactionReference,
    const QString& notes)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment ID must be greater than zero."));
    }
    if ((saleId == 0 && purchaseId == 0) ||
        (saleId != 0 && purchaseId != 0)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Exactly one of sale or purchase must be referenced."));
    }
    if (referenceNumber.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment reference number is required."));
    }
    if (amountMinor <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment amount must be greater than zero."));
    }
    QString error;
    if (!validateMethod(paymentMethod, error) ||
        !validateStatus(status, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    if (paymentDate.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment date is required."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    if (saleId != 0) {
        QSqlQuery sale(database);
        sale.prepare(QStringLiteral(
            "SELECT 1 FROM sales WHERE id=:id LIMIT 1;"));
        sale.bindValue(QStringLiteral(":id"), saleId);
        if (!sale.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to validate sale: %1")
                    .arg(sale.lastError().text()));
        }
        if (!sale.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced sale does not exist."));
        }
    } else {
        QSqlQuery purchase(database);
        purchase.prepare(QStringLiteral(
            "SELECT 1 FROM purchases WHERE id=:id LIMIT 1;"));
        purchase.bindValue(QStringLiteral(":id"), purchaseId);
        if (!purchase.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to validate purchase: %1")
                    .arg(purchase.lastError().text()));
        }
        if (!purchase.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced purchase does not exist."));
        }
    }
    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start payment update transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE payments SET "
        "sale_id=:sale_id, purchase_id=:purchase_id, "
        "reference_number=:reference_number, amount_minor=:amount_minor, "
        "payment_method=:payment_method, status=:status, "
        "payment_date=:payment_date, "
        "transaction_reference=:transaction_reference, notes=:notes, "
        "updated_at=:updated_at "
        "WHERE id=:id;"));
    query.bindValue(
        QStringLiteral(":sale_id"),
        saleId == 0 ? QVariant() : QVariant(saleId));
    query.bindValue(
        QStringLiteral(":purchase_id"),
        purchaseId == 0 ? QVariant() : QVariant(purchaseId));
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":amount_minor"), amountMinor);
    query.bindValue(QStringLiteral(":payment_method"), paymentMethod.trimmed().toUpper());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":payment_date"), paymentDate.trimmed());
    query.bindValue(
        QStringLiteral(":transaction_reference"),
        transactionReference.trimmed().isEmpty()
            ? QVariant()
            : transactionReference.trimmed());
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        QString operationError =
            QStringLiteral("Failed to update payment: %1")
                .arg(databaseError);
        if (databaseError.contains(
                QStringLiteral("completed payment"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("Completed payment records cannot be modified.");
        } else if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral("A payment with that reference number already exists.");
        }
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database, operationError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Payment was not found.")));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit payment update transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> PaymentRepository::deletePayment(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM payments WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete payment: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Payment was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> PaymentRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Payment ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Payment repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM payments WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check payment: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

QString PaymentRepository::rollbackFailure(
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

bool PaymentRepository::validateMethod(
    const QString& method,
    QString& error) const
{
    const QString normalized = method.trimmed().toUpper();
    if (normalized != QStringLiteral("CASH") &&
        normalized != QStringLiteral("CARD") &&
        normalized != QStringLiteral("BANK_TRANSFER") &&
        normalized != QStringLiteral("OTHER")) {
        error = QStringLiteral(
            "Payment method must be CASH, CARD, BANK_TRANSFER, or OTHER.");
        return false;
    }
    return true;
}

bool PaymentRepository::validateStatus(
    const QString& status,
    QString& error) const
{
    const QString normalized = status.trimmed().toUpper();
    if (normalized != QStringLiteral("PENDING") &&
        normalized != QStringLiteral("COMPLETED") &&
        normalized != QStringLiteral("FAILED") &&
        normalized != QStringLiteral("VOIDED")) {
        error = QStringLiteral(
            "Payment status must be PENDING, COMPLETED, FAILED, or VOIDED.");
        return false;
    }
    return true;
}

Payment PaymentRepository::paymentFromQuery(
    const QSqlQuery& query) const
{
    return Payment(
        query.value(0).toInt(),
        query.value(1).isNull() ? 0 : query.value(1).toInt(),
        query.value(2).isNull() ? 0 : query.value(2).toInt(),
        query.value(3).toString(),
        query.value(4).toLongLong(),
        query.value(5).toString(),
        query.value(6).toString(),
        query.value(7).toString(),
        query.value(8).isNull() ? QString() : query.value(8).toString(),
        query.value(9).isNull() ? QString() : query.value(9).toString(),
        query.value(10).toInt(),
        query.value(11).toString(),
        query.value(12).toString());
}

} // namespace smartstock
