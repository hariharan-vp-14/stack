#include "smartstock/repositories/SupplierRepository.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

SupplierRepository::SupplierRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> SupplierRepository::createSupplier(
    const QString& name,
    const QString& contactPerson,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    QString error;
    if (!validateName(name, error)) {
        return RepositoryResult<int>::failureResult(error);
    }
    if (!validateOptionalEmail(email, error)) {
        return RepositoryResult<int>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO suppliers("
        "name, contact_person, email, phone, address, "
        "tax_registration_number, notes, is_active"
        ") VALUES("
        ":name, :contact_person, :email, :phone, :address, "
        ":tax_registration_number, :notes, :is_active"
        ");"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(QStringLiteral(":contact_person"), nullableText(contactPerson));
    query.bindValue(
        QStringLiteral(":email"),
        email.trimmed().isEmpty()
            ? QVariant()
            : email.trimmed().toLower());
    query.bindValue(QStringLiteral(":phone"), nullableText(phone));
    query.bindValue(QStringLiteral(":address"), nullableText(address));
    query.bindValue(
        QStringLiteral(":tax_registration_number"),
        nullableText(taxRegistrationNumber));
    query.bindValue(QStringLiteral(":notes"), nullableText(notes));
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    if (!query.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create supplier: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Supplier> SupplierRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Supplier>::failureResult(
            QStringLiteral("Supplier ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Supplier>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, contact_person, email, phone, address, "
        "tax_registration_number, notes, is_active, created_at, updated_at "
        "FROM suppliers WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Supplier>::failureResult(
            QStringLiteral("Failed to retrieve supplier: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Supplier>::failureResult(
            QStringLiteral("Supplier was not found."));
    }
    return RepositoryResult<Supplier>::successResult(
        supplierFromQuery(query));
}

RepositoryResult<std::vector<Supplier>> SupplierRepository::findByName(
    const QString& name) const
{
    QString error;
    if (!validateName(name, error)) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, contact_person, email, phone, address, "
        "tax_registration_number, notes, is_active, created_at, updated_at "
        "FROM suppliers WHERE name=:name ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Failed to retrieve suppliers: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Supplier> suppliers;
    while (query.next()) {
        suppliers.push_back(supplierFromQuery(query));
    }
    return RepositoryResult<std::vector<Supplier>>::successResult(
        std::move(suppliers));
}

RepositoryResult<void> SupplierRepository::updateSupplier(
    int id,
    const QString& name,
    const QString& contactPerson,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier ID must be greater than zero."));
    }
    QString error;
    if (!validateName(name, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    if (!validateOptionalEmail(email, error)) {
        return RepositoryResult<void>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    RepositoryResult<Supplier> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE suppliers SET "
        "name=:name, contact_person=:contact_person, email=:email, "
        "phone=:phone, address=:address, "
        "tax_registration_number=:tax_registration_number, "
        "notes=:notes, is_active=:is_active, updated_at=:updated_at "
        "WHERE id=:id;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(QStringLiteral(":contact_person"), nullableText(contactPerson));
    query.bindValue(
        QStringLiteral(":email"),
        email.trimmed().isEmpty()
            ? QVariant()
            : email.trimmed().toLower());
    query.bindValue(QStringLiteral(":phone"), nullableText(phone));
    query.bindValue(QStringLiteral(":address"), nullableText(address));
    query.bindValue(
        QStringLiteral(":tax_registration_number"),
        nullableText(taxRegistrationNumber));
    query.bindValue(QStringLiteral(":notes"), nullableText(notes));
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update supplier: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SupplierRepository::deleteSupplier(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    RepositoryResult<Supplier> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM suppliers WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(QStringLiteral("FOREIGN KEY"), Qt::CaseInsensitive) ||
            databaseError.contains(QStringLiteral("constraint failed"), Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Supplier cannot be deleted because it is referenced by purchase records."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete supplier: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Supplier was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> SupplierRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Supplier ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM suppliers WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check supplier: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> SupplierRepository::emailExists(
    const QString& email) const
{
    QString error;
    if (!validateOptionalEmail(email, error)) {
        return RepositoryResult<bool>::failureResult(error);
    }
    if (email.trimmed().isEmpty()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Email is required for this lookup."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM suppliers "
        "WHERE LOWER(email)=LOWER(:email) LIMIT 1;"));
    query.bindValue(QStringLiteral(":email"), email.trimmed());
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check supplier email: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

bool SupplierRepository::validateName(
    const QString& name,
    QString& error) const
{
    if (name.trimmed().isEmpty()) {
        error = QStringLiteral("Supplier name is required.");
        return false;
    }
    return true;
}

bool SupplierRepository::validateOptionalEmail(
    const QString& email,
    QString& error) const
{
    const QString normalized = email.trimmed();
    if (normalized.isEmpty()) {
        error.clear();
        return true;
    }
    static const QRegularExpression pattern(
        QStringLiteral(
            "^[A-Z0-9.!#$%&'*+/=?^_`{|}~-]+@[A-Z0-9-]+(?:\\.[A-Z0-9-]+)+$"),
        QRegularExpression::CaseInsensitiveOption);
    if (!pattern.match(normalized).hasMatch()) {
        error = QStringLiteral("Email format is invalid.");
        return false;
    }
    return true;
}

QVariant SupplierRepository::nullableText(
    const QString& value) const
{
    return value.trimmed().isEmpty()
        ? QVariant()
        : QVariant(value.trimmed());
}

Supplier SupplierRepository::supplierFromQuery(
    const QSqlQuery& query) const
{
    return Supplier(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).isNull() ? QString() : query.value(2).toString(),
        query.value(3).isNull() ? QString() : query.value(3).toString(),
        query.value(4).isNull() ? QString() : query.value(4).toString(),
        query.value(5).isNull() ? QString() : query.value(5).toString(),
        query.value(6).isNull() ? QString() : query.value(6).toString(),
        query.value(7).isNull() ? QString() : query.value(7).toString(),
        query.value(8).toInt() == 1,
        query.value(9).toString(),
        query.value(10).toString());
}

RepositoryResult<std::vector<Supplier>> SupplierRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, name, contact_person, email, phone, address, "
            "tax_registration_number, notes, is_active, created_at, updated_at "
            "FROM suppliers ORDER BY name ASC, id ASC;"))) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Failed to retrieve suppliers: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Supplier> suppliers;
    while (query.next()) {
        suppliers.push_back(supplierFromQuery(query));
    }
    return RepositoryResult<std::vector<Supplier>>::successResult(
        std::move(suppliers));
}

RepositoryResult<std::vector<Supplier>> SupplierRepository::findByEmail(
    const QString& email) const
{
    QString error;
    if (!validateOptionalEmail(email, error)) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(error);
    }
    if (email.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Email is required for this lookup."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Supplier repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, contact_person, email, phone, address, "
        "tax_registration_number, notes, is_active, created_at, updated_at "
        "FROM suppliers WHERE LOWER(email)=LOWER(:email) "
        "ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":email"), email.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Supplier>>::failureResult(
            QStringLiteral("Failed to retrieve suppliers: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Supplier> suppliers;
    while (query.next()) {
        suppliers.push_back(supplierFromQuery(query));
    }
    return RepositoryResult<std::vector<Supplier>>::successResult(
        std::move(suppliers));
}

} // namespace smartstock
