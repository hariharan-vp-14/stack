#include "smartstock/models/Role.h"

#include <utility>

namespace smartstock {

Role::Role(int id, QString name, QString description, QString createdAt)
    : m_id(id),
      m_name(std::move(name)),
      m_description(std::move(description)),
      m_createdAt(std::move(createdAt))
{
}

int Role::id() const
{
    return m_id;
}

const QString& Role::name() const
{
    return m_name;
}

const QString& Role::description() const
{
    return m_description;
}

const QString& Role::createdAt() const
{
    return m_createdAt;
}

} // namespace smartstock
