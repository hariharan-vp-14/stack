#include "smartstock/repositories/RoleRepository.h"

#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

RoleRepository::RoleRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> RoleRepository::createRole(
    const QString& name,
    const QString& description)
{
    QString validationError;
    if (!validateRoleName(name, validationError)) {
        return RepositoryResult<int>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO roles(name, description) "
        "VALUES(:name, :description);"));
    query.bindValue(QStringLiteral(":name"), name.trimmed().toUpper());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed());
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("A role with that name already exists."));
        }
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create role: %1")
                .arg(databaseError));
    }

    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Role> RoleRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, created_at "
        "FROM roles WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Failed to retrieve role: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Role was not found."));
    }

    return RepositoryResult<Role>::successResult(roleFromQuery(query));
}

RepositoryResult<Role> RoleRepository::findByName(
    const QString& name) const
{
    QString validationError;
    if (!validateRoleName(name, validationError)) {
        return RepositoryResult<Role>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, created_at "
        "FROM roles WHERE name=:name LIMIT 1;"));
    query.bindValue(
        QStringLiteral(":name"),
        name.trimmed().toUpper());
    if (!query.exec()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Failed to retrieve role: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("Role was not found."));
    }

    return RepositoryResult<Role>::successResult(roleFromQuery(query));
}

RepositoryResult<std::vector<Role>> RoleRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Role>>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, name, description, created_at "
            "FROM roles ORDER BY name ASC;"))) {
        return RepositoryResult<std::vector<Role>>::failureResult(
            QStringLiteral("Failed to retrieve roles: %1")
                .arg(query.lastError().text()));
    }

    std::vector<Role> roles;
    while (query.next()) {
        roles.push_back(roleFromQuery(query));
    }
    return RepositoryResult<std::vector<Role>>::successResult(
        std::move(roles));
}

RepositoryResult<void> RoleRepository::updateRole(
    int id,
    const QString& name,
    const QString& description)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QString validationError;
    if (!validateRoleName(name, validationError)) {
        return RepositoryResult<void>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    RepositoryResult<Role> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    if (isProtectedSystemRole(existing.value.name()) &&
        existing.value.name() != name.trimmed().toUpper()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("System role names cannot be changed."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE roles "
        "SET name=:name, description=:description "
        "WHERE id=:id;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed().toUpper());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed());
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update role: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role was not found."));
    }

    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> RoleRepository::deleteRole(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    RepositoryResult<Role> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }
    if (isProtectedSystemRole(existing.value.name())) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("System roles cannot be deleted."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM roles WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete role: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Role was not found."));
    }

    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> RoleRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Role repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM roles WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check role: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

bool RoleRepository::validateRoleName(
    const QString& name,
    QString& error) const
{
    const QString normalized = name.trimmed().toUpper();
    if (normalized.isEmpty()) {
        error = QStringLiteral("Role name is required.");
        return false;
    }
    if (normalized != QStringLiteral("ADMIN") &&
        normalized != QStringLiteral("EMPLOYEE")) {
        error = QStringLiteral(
            "Role name must be either ADMIN or EMPLOYEE.");
        return false;
    }
    return true;
}

bool RoleRepository::isProtectedSystemRole(
    const QString& name) const
{
    const QString normalized = name.trimmed().toUpper();
    return normalized == QStringLiteral("ADMIN") ||
           normalized == QStringLiteral("EMPLOYEE");
}

Role RoleRepository::roleFromQuery(
    const QSqlQuery& query) const
{
    return Role(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).isNull()
            ? QString()
            : query.value(2).toString(),
        query.value(3).toString());
}

} // namespace smartstock
