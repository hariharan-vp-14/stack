#include "smartstock/services/ApplicationSettingsService.h"

#include "smartstock/repositories/ApplicationSettingsRepository.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

ApplicationSettingsService::ApplicationSettingsService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<ApplicationSetting>
ApplicationSettingsService::getSetting(
    const QString& key) const
{
    return ApplicationSettingsRepository(
        m_connectionName).getSetting(key);
}

RepositoryResult<std::vector<ApplicationSetting>>
ApplicationSettingsService::getAllSettings() const
{
    return ApplicationSettingsRepository(
        m_connectionName).getAllSettings();
}

RepositoryResult<void> ApplicationSettingsService::createSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    return ApplicationSettingsRepository(
        m_connectionName).createSetting(
            key,
            value,
            valueType,
            description,
            actor.value.id());
}

RepositoryResult<void> ApplicationSettingsService::updateSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    return ApplicationSettingsRepository(
        m_connectionName).updateSetting(
            key,
            value,
            valueType,
            description,
            actor.value.id());
}

RepositoryResult<void> ApplicationSettingsService::upsertSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    return ApplicationSettingsRepository(
        m_connectionName).upsertSetting(
            key,
            value,
            valueType,
            description,
            actor.value.id());
}

} // namespace smartstock
