#include "smartstock/services/AuditService.h"

#include "smartstock/repositories/AuditLogRepository.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

AuditService::AuditService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> AuditService::recordEvent(
    const QString& action,
    const QString& entityType,
    int entityId,
    const QString& previousValue,
    const QString& newValue,
    const QString& details)
{
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<int>::failureResult(actor.error);
    }
    return AuditLogRepository(
        m_connectionName).createAuditLog(
            actor.value.id(),
            action,
            entityType,
            entityId,
            previousValue,
            newValue,
            details);
}

RepositoryResult<std::vector<AuditLog>>
AuditService::findAll() const
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            authorization.error);
    }
    return AuditLogRepository(
        m_connectionName).findAll();
}

RepositoryResult<std::vector<AuditLog>>
AuditService::findByUser(int userId) const
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            authorization.error);
    }
    return AuditLogRepository(
        m_connectionName).findByUserId(userId);
}

RepositoryResult<std::vector<AuditLog>>
AuditService::findByAction(const QString& action) const
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            authorization.error);
    }
    return AuditLogRepository(
        m_connectionName).findByAction(action);
}

RepositoryResult<std::vector<AuditLog>>
AuditService::findByEntity(
    const QString& entityType,
    int entityId) const
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            authorization.error);
    }
    return AuditLogRepository(
        m_connectionName).findByEntity(entityType, entityId);
}

RepositoryResult<std::vector<AuditLog>>
AuditService::findByDateRange(
    const QString& fromDate,
    const QString& toDate) const
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<std::vector<AuditLog>>::failureResult(
            authorization.error);
    }
    return AuditLogRepository(
        m_connectionName).findByDateRange(fromDate, toDate);
}

} // namespace smartstock
