#pragma once

#include "smartstock/models/ApplicationSetting.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class ApplicationSettingsRepository
{
public:
    explicit ApplicationSettingsRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<ApplicationSetting> getSetting(
        const QString& key) const;
    [[nodiscard]] RepositoryResult<std::vector<ApplicationSetting>>
        getAllSettings() const;
    [[nodiscard]] RepositoryResult<void> createSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description,
        int updatedBy);
    [[nodiscard]] RepositoryResult<void> updateSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description,
        int updatedBy);
    [[nodiscard]] RepositoryResult<void> upsertSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        const QString& description,
        int updatedBy);
    [[nodiscard]] RepositoryResult<void> deleteSetting(
        const QString& key);

private:
    [[nodiscard]] bool validateSetting(
        const QString& key,
        const QString& value,
        const QString& valueType,
        QString& error) const;
    [[nodiscard]] ApplicationSetting settingFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
