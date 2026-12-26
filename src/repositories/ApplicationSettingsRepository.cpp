#include "smartstock/repositories/ApplicationSettingsRepository.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QVariant>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

ApplicationSettingsRepository::ApplicationSettingsRepository(
    QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

ApplicationSetting ApplicationSettingsRepository::settingFromQuery(
    const QSqlQuery& query) const
{
    return ApplicationSetting(
        query.value(0).toString(),
        query.value(1).toString(),
        query.value(2).toString(),
        query.value(3).isNull() ? QString() : query.value(3).toString(),
        query.value(4).isNull() ? 0 : query.value(4).toInt(),
        query.value(5).toString(),
        query.value(6).toString());
}

bool ApplicationSettingsRepository::validateSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    QString& error) const
{
    if (key.trimmed().isEmpty()) {
        error = QStringLiteral("Setting key is required.");
        return false;
    }
    const QString normalizedType = valueType.trimmed().toUpper();
    if (normalizedType != QStringLiteral("STRING") &&
        normalizedType != QStringLiteral("INTEGER") &&
        normalizedType != QStringLiteral("BOOLEAN") &&
        normalizedType != QStringLiteral("JSON")) {
        error = QStringLiteral(
            "Setting type must be STRING, INTEGER, BOOLEAN, or JSON.");
        return false;
    }
    if (normalizedType == QStringLiteral("INTEGER")) {
        const QString normalized = value;
        if (normalized.isEmpty()) {
            error = QStringLiteral("INTEGER setting value is required.");
            return false;
        }
        if (normalized != normalized.trimmed()) {
            error = QStringLiteral("INTEGER setting value is invalid.");
            return false;
        }
        qsizetype digitStart = 0;
        if (normalized.at(0) == '+' || normalized.at(0) == '-') {
            digitStart = 1;
        }
        if (digitStart == normalized.size()) {
            error = QStringLiteral("INTEGER setting value is invalid.");
            return false;
        }
        for (qsizetype i = digitStart; i < normalized.size(); ++i) {
            const QChar ch = normalized.at(i);
            if (ch < '0' || ch > '9') {
                error = QStringLiteral("INTEGER setting value is invalid.");
                return false;
            }
        }
        bool ok = false;
        normalized.toLongLong(&ok, 10);
        if (!ok) {
            error = QStringLiteral("INTEGER setting value is out of range.");
            return false;
        }
    } else if (normalizedType == QStringLiteral("BOOLEAN")) {
        const QString normalized = value.trimmed();
        if (normalized != QStringLiteral("true") &&
            normalized != QStringLiteral("false") &&
            normalized != QStringLiteral("1") &&
            normalized != QStringLiteral("0")) {
            error = QStringLiteral(
                "BOOLEAN setting value must be true, false, 1, or 0.");
            return false;
        }
    } else if (normalizedType == QStringLiteral("JSON")) {
        QJsonParseError parseError;
        QJsonDocument::fromJson(value.toUtf8(), &parseError);
        if (parseError.error == QJsonParseError::NoError) {
            return true;
        }
        error = QStringLiteral("JSON setting value is invalid.");
        return false;
    }
    return true;
}

RepositoryResult<ApplicationSetting>
ApplicationSettingsRepository::getSetting(
    const QString& key) const
{
    if (key.trimmed().isEmpty()) {
        return RepositoryResult<ApplicationSetting>::failureResult(
            QStringLiteral("Setting key is required."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<ApplicationSetting>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT key, value, value_type, description, updated_by, "
        "created_at, updated_at "
        "FROM application_settings WHERE key=:key LIMIT 1;"));
    query.bindValue(QStringLiteral(":key"), key.trimmed());
    if (!query.exec()) {
        return RepositoryResult<ApplicationSetting>::failureResult(
            QStringLiteral("Failed to retrieve setting: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<ApplicationSetting>::failureResult(
            QStringLiteral("Setting was not found."));
    }
    return RepositoryResult<ApplicationSetting>::successResult(
        settingFromQuery(query));
}

RepositoryResult<std::vector<ApplicationSetting>>
ApplicationSettingsRepository::getAllSettings() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<ApplicationSetting>>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT key, value, value_type, description, updated_by, "
            "created_at, updated_at "
            "FROM application_settings ORDER BY key ASC;"))) {
        return RepositoryResult<std::vector<ApplicationSetting>>::failureResult(
            QStringLiteral("Failed to retrieve settings: %1")
                .arg(query.lastError().text()));
    }
    std::vector<ApplicationSetting> settings;
    while (query.next()) {
        settings.push_back(settingFromQuery(query));
    }
    return RepositoryResult<std::vector<ApplicationSetting>>::successResult(
        std::move(settings));
}

RepositoryResult<void> ApplicationSettingsRepository::createSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description,
    int updatedBy)
{
    QString error;
    if (!validateSetting(key, value, valueType, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    if (updatedBy < 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Updated-by user ID cannot be negative."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    if (updatedBy > 0) {
        QSqlQuery user(database);
        user.prepare(QStringLiteral(
            "SELECT 1 FROM users WHERE id=:id LIMIT 1;"));
        user.bindValue(QStringLiteral(":id"), updatedBy);
        if (!user.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to validate setting user: %1")
                    .arg(user.lastError().text()));
        }
        if (!user.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced setting user does not exist."));
        }
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO application_settings("
        "key, value, value_type, description, updated_by"
        ") VALUES(:key, :value, :value_type, :description, :updated_by);"));
    query.bindValue(QStringLiteral(":key"), key.trimmed());
    query.bindValue(
        QStringLiteral(":value"),
        valueType.trimmed().toUpper() == QStringLiteral("INTEGER")
            ? value.trimmed()
            : value);
    query.bindValue(
        QStringLiteral(":value_type"),
        valueType.trimmed().toUpper());
    query.bindValue(
        QStringLiteral(":description"),
        description.isEmpty() ? QVariant() : QVariant(description));
    query.bindValue(
        QStringLiteral(":updated_by"),
        updatedBy > 0 ? QVariant(updatedBy) : QVariant());
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A setting with that key already exists."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to create setting: %1")
                .arg(databaseError));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> ApplicationSettingsRepository::updateSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description,
    int updatedBy)
{
    QString error;
    if (!validateSetting(key, value, valueType, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    if (updatedBy < 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Updated-by user ID cannot be negative."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    if (updatedBy > 0) {
        QSqlQuery user(database);
        user.prepare(QStringLiteral(
            "SELECT 1 FROM users WHERE id=:id LIMIT 1;"));
        user.bindValue(QStringLiteral(":id"), updatedBy);
        if (!user.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to validate setting user: %1")
                    .arg(user.lastError().text()));
        }
        if (!user.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced setting user does not exist."));
        }
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE application_settings SET "
        "value=:value, value_type=:value_type, description=:description, "
        "updated_by=:updated_by "
        "WHERE key=:key;"));
    query.bindValue(QStringLiteral(":key"), key.trimmed());
    query.bindValue(
        QStringLiteral(":value"),
        valueType.trimmed().toUpper() == QStringLiteral("INTEGER")
            ? value.trimmed()
            : value);
    query.bindValue(
        QStringLiteral(":value_type"),
        valueType.trimmed().toUpper());
    query.bindValue(
        QStringLiteral(":description"),
        description.isEmpty() ? QVariant() : QVariant(description));
    query.bindValue(
        QStringLiteral(":updated_by"),
        updatedBy > 0 ? QVariant(updatedBy) : QVariant());
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update setting: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Setting was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> ApplicationSettingsRepository::upsertSetting(
    const QString& key,
    const QString& value,
    const QString& valueType,
    const QString& description,
    int updatedBy)
{
    QString error;
    if (!validateSetting(key, value, valueType, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    if (updatedBy < 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Updated-by user ID cannot be negative."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    if (updatedBy > 0) {
        QSqlQuery user(database);
        user.prepare(QStringLiteral(
            "SELECT 1 FROM users WHERE id=:id LIMIT 1;"));
        user.bindValue(QStringLiteral(":id"), updatedBy);
        if (!user.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to validate setting user: %1")
                    .arg(user.lastError().text()));
        }
        if (!user.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced setting user does not exist."));
        }
    }
    if (!database.transaction()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start setting upsert transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO application_settings("
        "key, value, value_type, description, updated_by"
        ") VALUES(:key, :value, :value_type, :description, :updated_by) "
        "ON CONFLICT(key) DO UPDATE SET "
        "value=excluded.value, "
        "value_type=excluded.value_type, "
        "description=excluded.description, "
        "updated_by=excluded.updated_by;"));
    query.bindValue(QStringLiteral(":key"), key.trimmed());
    query.bindValue(
        QStringLiteral(":value"),
        valueType.trimmed().toUpper() == QStringLiteral("INTEGER")
            ? value.trimmed()
            : value);
    query.bindValue(
        QStringLiteral(":value_type"),
        valueType.trimmed().toUpper());
    query.bindValue(
        QStringLiteral(":description"),
        description.isEmpty() ? QVariant() : QVariant(description));
    query.bindValue(
        QStringLiteral(":updated_by"),
        updatedBy > 0 ? QVariant(updatedBy) : QVariant());
    if (!query.exec()) {
        const QString databaseError =
            QStringLiteral("Failed to upsert setting: %1")
                .arg(query.lastError().text());
        if (!database.rollback()) {
            return RepositoryResult<void>::failureResult(
                databaseError + QStringLiteral(" Rollback failed: %1")
                                    .arg(database.lastError().text()));
        }
        return RepositoryResult<void>::failureResult(databaseError);
    }
    if (!database.commit()) {
        const QString databaseError =
            QStringLiteral("Failed to commit setting upsert transaction.");
        if (!database.rollback()) {
            return RepositoryResult<void>::failureResult(
                databaseError + QStringLiteral(" Rollback failed: %1")
                                    .arg(database.lastError().text()));
        }
        return RepositoryResult<void>::failureResult(databaseError);
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> ApplicationSettingsRepository::deleteSetting(
    const QString& key)
{
    if (key.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Setting key is required."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Application settings database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "DELETE FROM application_settings WHERE key=:key;"));
    query.bindValue(QStringLiteral(":key"), key.trimmed());
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete setting: %1")
                .arg(query.lastError().text()));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Setting was not found."));
    }
    return RepositoryResult<void>::successResult();
}

} // namespace smartstock
