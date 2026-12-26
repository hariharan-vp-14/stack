#pragma once

#include "smartstock/models/AuditLog.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class AuditLogRepository
{
public:
    explicit AuditLogRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createAuditLog(
        int userId,
        const QString& action,
        const QString& entityType,
        int entityId,
        const QString& previousValue,
        const QString& newValue,
        const QString& details);
    [[nodiscard]] RepositoryResult<AuditLog> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findByUserId(
        int userId) const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findByAction(
        const QString& action) const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findByEntity(
        const QString& entityType,
        int entityId = 0) const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findByDateRange(
        const QString& fromDate,
        const QString& toDate) const;

private:
    [[nodiscard]] bool containsSensitiveContent(
        const QString& value) const;
    [[nodiscard]] AuditLog auditLogFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
