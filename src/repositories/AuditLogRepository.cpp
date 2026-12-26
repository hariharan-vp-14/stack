#include "smartstock/repositories/AuditLogRepository.h"

#include <QVariant>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

AuditLogRepository::AuditLogRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

bool AuditLogRepository::containsSensitiveContent(
    const QString& value) const
{
    const QString normalized = value.toLower();
    return normalized.contains(QStringLiteral("password")) ||
           normalized.contains(QStringLiteral("password_hash")) ||
           normalized.contains(QStringLiteral("password_salt")) ||
           normalized.contains(QStringLiteral("token")) ||
           normalized.contains(QStringLiteral("secret"));
}

RepositoryResult<int> AuditLogRepository::createAuditLog(
    int userId,
    const QString& action,
    const QString& entityType,
    int entityId,
    const QString& previousValue,
    const QString& newValue,
    const QString& details)
{
    if (action.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Audit action is required."));
    }
    if (entityType.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Audit entity type is required."));
    }
    if (containsSensitiveContent(previousValue) ||
        containsSensitiveContent(newValue) ||
        containsSensitiveContent(details)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sensitive credentials are not allowed in audit logs."));
    }
    if (userId < 0 || entityId < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Audit identifiers cannot be negative."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    if (userId > 0) {
        QSqlQuery user(database);
        user.prepare(QStringLiteral(
            "SELECT 1 FROM users WHERE id=:id LIMIT 1;"));
        user.bindValue(QStringLiteral(":id"), userId);
        if (!user.exec()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("Failed to validate audit user: %1")
                    .arg(user.lastError().text()));
        }
        if (!user.next()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced audit user does not exist."));
        }
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO audit_logs("
        "user_id, action, entity_type, entity_id, "
        "previous_value, new_value, details"
        ") VALUES("
        ":user_id, :action, :entity_type, :entity_id, "
        ":previous_value, :new_value, :details"
        ");"));
    query.bindValue(
        QStringLiteral(":user_id"),
        userId == 0 ? QVariant() : QVariant(userId));
    query.bindValue(QStringLiteral(":action"), action.trimmed());
    query.bindValue(QStringLiteral(":entity_type"), entityType.trimmed());
    query.bindValue(
        QStringLiteral(":entity_id"),
        entityId == 0 ? QVariant() : QVariant(entityId));
    query.bindValue(
        QStringLiteral(":previous_value"),
        previousValue.isEmpty() ? QVariant() : QVariant(previousValue));
    query.bindValue(
        QStringLiteral(":new_value"),
        newValue.isEmpty() ? QVariant() : QVariant(newValue));
    query.bindValue(
        QStringLiteral(":details"),
        details.isEmpty() ? QVariant() : QVariant(details));
    if (!query.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create audit log: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

AuditLog AuditLogRepository::auditLogFromQuery(
    const QSqlQuery& query) const
{
    return AuditLog(
        query.value(0).toInt(),
        query.value(1).isNull() ? 0 : query.value(1).toInt(),
        query.value(2).toString(),
        query.value(3).toString(),
        query.value(4).isNull() ? 0 : query.value(4).toInt(),
        query.value(5).isNull() ? QString() : query.value(5).toString(),
        query.value(6).isNull() ? QString() : query.value(6).toString(),
        query.value(7).isNull() ? QString() : query.value(7).toString(),
        query.value(8).toString());
}

RepositoryResult<AuditLog> AuditLogRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<AuditLog>::failureResult(
            QStringLiteral("Audit log ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<AuditLog>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, user_id, action, entity_type, entity_id, "
        "previous_value, new_value, details, created_at "
        "FROM audit_logs WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<AuditLog>::failureResult(
            QStringLiteral("Failed to retrieve audit log: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<AuditLog>::failureResult(
            QStringLiteral("Audit log was not found."));
    }
    return RepositoryResult<AuditLog>::successResult(
        auditLogFromQuery(query));
}

RepositoryResult<std::vector<AuditLog>> AuditLogRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, user_id, action, entity_type, entity_id, "
            "previous_value, new_value, details, created_at "
            "FROM audit_logs ORDER BY id DESC;"))) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Failed to retrieve audit logs: %1")
                .arg(query.lastError().text()));
    }
    std::vector<AuditLog> logs;
    while (query.next()) {
        logs.push_back(auditLogFromQuery(query));
    }
    return RepositoryResult<std::vector<AuditLog>>::successResult(
        std::move(logs));
}

RepositoryResult<std::vector<AuditLog>>
AuditLogRepository::findByUserId(int userId) const
{
    if (userId <= 0) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("User ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, user_id, action, entity_type, entity_id, "
        "previous_value, new_value, details, created_at "
        "FROM audit_logs WHERE user_id=:user_id ORDER BY id DESC;"));
    query.bindValue(QStringLiteral(":user_id"), userId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Failed to retrieve audit logs: %1")
                .arg(query.lastError().text()));
    }
    std::vector<AuditLog> logs;
    while (query.next()) {
        logs.push_back(auditLogFromQuery(query));
    }
    return RepositoryResult<std::vector<AuditLog>>::successResult(
        std::move(logs));
}

RepositoryResult<std::vector<AuditLog>>
AuditLogRepository::findByAction(const QString& action) const
{
    if (action.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit action is required."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, user_id, action, entity_type, entity_id, "
        "previous_value, new_value, details, created_at "
        "FROM audit_logs WHERE action=:action ORDER BY id DESC;"));
    query.bindValue(QStringLiteral(":action"), action.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Failed to retrieve audit logs: %1")
                .arg(query.lastError().text()));
    }
    std::vector<AuditLog> logs;
    while (query.next()) {
        logs.push_back(auditLogFromQuery(query));
    }
    return RepositoryResult<std::vector<AuditLog>>::successResult(
        std::move(logs));
}

RepositoryResult<std::vector<AuditLog>>
AuditLogRepository::findByEntity(
    const QString& entityType,
    int entityId) const
{
    if (entityType.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit entity type is required."));
    }
    if (entityId < 0) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit entity ID cannot be negative."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (entityId > 0) {
        query.prepare(QStringLiteral(
            "SELECT id, user_id, action, entity_type, entity_id, "
            "previous_value, new_value, details, created_at "
            "FROM audit_logs "
            "WHERE entity_type=:entity_type "
            "AND entity_id=:entity_id "
            "ORDER BY id DESC;"));
        query.bindValue(QStringLiteral(":entity_id"), entityId);
    } else {
        query.prepare(QStringLiteral(
            "SELECT id, user_id, action, entity_type, entity_id, "
            "previous_value, new_value, details, created_at "
            "FROM audit_logs "
            "WHERE entity_type=:entity_type "
            "ORDER BY id DESC;"));
    }
    query.bindValue(QStringLiteral(":entity_type"), entityType.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Failed to retrieve audit logs: %1")
                .arg(query.lastError().text()));
    }
    std::vector<AuditLog> logs;
    while (query.next()) {
        logs.push_back(auditLogFromQuery(query));
    }
    return RepositoryResult<std::vector<AuditLog>>::successResult(
        std::move(logs));
}

RepositoryResult<std::vector<AuditLog>>
AuditLogRepository::findByDateRange(
    const QString& fromDate,
    const QString& toDate) const
{
    if (fromDate.trimmed().isEmpty() || toDate.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Both audit date bounds are required."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Audit log repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, user_id, action, entity_type, entity_id, "
        "previous_value, new_value, details, created_at "
        "FROM audit_logs "
        "WHERE created_at>=:from_date "
        "AND created_at<=:to_date "
        "ORDER BY created_at DESC, id DESC;"));
    query.bindValue(QStringLiteral(":from_date"), fromDate.trimmed());
    query.bindValue(QStringLiteral(":to_date"), toDate.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            QStringLiteral("Failed to retrieve audit logs: %1")
                .arg(query.lastError().text()));
    }
    std::vector<AuditLog> logs;
    while (query.next()) {
        logs.push_back(auditLogFromQuery(query));
    }
    return RepositoryResult<std::vector<AuditLog>>::successResult(
        std::move(logs));
}

} // namespace smartstock
