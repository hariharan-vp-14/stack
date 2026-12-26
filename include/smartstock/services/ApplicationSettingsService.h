#pragma once

#include "smartstock/models/ApplicationSetting.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <vector>

namespace smartstock {

class AuthorizationService;

class ApplicationSettingsService
{
public:
    explicit ApplicationSettingsService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<ApplicationSetting> getSetting(
        const QString& key) const;
    [[nodiscard]] RepositoryResult<std::vector<ApplicationSetting>>
        getAllSettings() const;
    [[nodiscard]] RepositoryResult<void> createSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description);
    [[nodiscard]] RepositoryResult<void> updateSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description);
    [[nodiscard]] RepositoryResult<void> upsertSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description);

private:
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
