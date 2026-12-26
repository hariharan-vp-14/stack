#pragma once

#include <QString>

namespace smartstock {

class ApplicationSetting
{
public:
    ApplicationSetting() = default;
    ApplicationSetting(
        QString key,
        QString value,
        QString valueType,
        QString description,
        int updatedBy,
        QString createdAt,
        QString updatedAt);

    [[nodiscard]] const QString& key() const;
    [[nodiscard]] const QString& value() const;
    [[nodiscard]] const QString& valueType() const;
    [[nodiscard]] const QString& description() const;
    [[nodiscard]] int updatedBy() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

private:
    QString m_key;
    QString m_value;
    QString m_valueType;
    QString m_description;
    int m_updatedBy = 0;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
