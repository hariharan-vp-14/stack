#pragma once

#include "smartstock/models/AuditLog.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <vector>

namespace smartstock {

class AuthorizationService;

class AuditService
{
public:
    explicit AuditService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> recordEvent(
        const QString& action,
        const QString& entityType,
        int entityId,
        const QString& previousValue,
        const QString& newValue,
        const QString& details);
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<AuditLog>> findByUser(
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
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
