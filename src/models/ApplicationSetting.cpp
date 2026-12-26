#include "smartstock/models/ApplicationSetting.h"

#include <utility>

namespace smartstock {

ApplicationSetting::ApplicationSetting(
    QString key,
    QString value,
    QString valueType,
    QString description,
    int updatedBy,
    QString createdAt,
    QString updatedAt)
    : m_key(std::move(key)),
      m_value(std::move(value)),
      m_valueType(std::move(valueType)),
      m_description(std::move(description)),
      m_updatedBy(updatedBy),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

const QString& ApplicationSetting::key() const { return m_key; }
const QString& ApplicationSetting::value() const { return m_value; }
const QString& ApplicationSetting::valueType() const { return m_valueType; }
const QString& ApplicationSetting::description() const { return m_description; }
int ApplicationSetting::updatedBy() const { return m_updatedBy; }
const QString& ApplicationSetting::createdAt() const { return m_createdAt; }
const QString& ApplicationSetting::updatedAt() const { return m_updatedAt; }

} // namespace smartstock
