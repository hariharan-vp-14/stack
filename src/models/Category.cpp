#include "smartstock/models/Category.h"

#include <utility>

namespace smartstock {

Category::Category(
    int id,
    QString name,
    QString description,
    bool isActive,
    QString createdAt,
    QString updatedAt)
    : m_id(id),
      m_name(std::move(name)),
      m_description(std::move(description)),
      m_isActive(isActive),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

int Category::id() const
{
    return m_id;
}

const QString& Category::name() const
{
    return m_name;
}

const QString& Category::description() const
{
    return m_description;
}

bool Category::isActive() const
{
    return m_isActive;
}

const QString& Category::createdAt() const
{
    return m_createdAt;
}

const QString& Category::updatedAt() const
{
    return m_updatedAt;
}

void Category::setId(int id)
{
    m_id = id;
}

void Category::setName(QString name)
{
    m_name = std::move(name);
}

void Category::setDescription(QString description)
{
    m_description = std::move(description);
}

void Category::setIsActive(bool isActive)
{
    m_isActive = isActive;
}

void Category::setCreatedAt(QString createdAt)
{
    m_createdAt = std::move(createdAt);
}

void Category::setUpdatedAt(QString updatedAt)
{
    m_updatedAt = std::move(updatedAt);
}

} // namespace smartstock
