#include "smartstock/models/User.h"

#include <utility>

namespace smartstock {

User::User(
    int id,
    QString fullName,
    QString email,
    int roleId,
    bool isActive,
    QString createdAt,
    QString updatedAt,
    QString lastLoginAt)
    : m_id(id),
      m_fullName(std::move(fullName)),
      m_email(std::move(email)),
      m_roleId(roleId),
      m_isActive(isActive),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt)),
      m_lastLoginAt(std::move(lastLoginAt))
{
}

int User::id() const
{
    return m_id;
}

const QString& User::fullName() const
{
    return m_fullName;
}

const QString& User::email() const
{
    return m_email;
}

int User::roleId() const
{
    return m_roleId;
}

bool User::isActive() const
{
    return m_isActive;
}

const QString& User::createdAt() const
{
    return m_createdAt;
}

const QString& User::updatedAt() const
{
    return m_updatedAt;
}

const QString& User::lastLoginAt() const
{
    return m_lastLoginAt;
}

void User::setId(int id)
{
    m_id = id;
}

void User::setFullName(QString fullName)
{
    m_fullName = std::move(fullName);
}

void User::setEmail(QString email)
{
    m_email = std::move(email);
}

void User::setRoleId(int roleId)
{
    m_roleId = roleId;
}

void User::setIsActive(bool isActive)
{
    m_isActive = isActive;
}

void User::setCreatedAt(QString createdAt)
{
    m_createdAt = std::move(createdAt);
}

void User::setUpdatedAt(QString updatedAt)
{
    m_updatedAt = std::move(updatedAt);
}

void User::setLastLoginAt(QString lastLoginAt)
{
    m_lastLoginAt = std::move(lastLoginAt);
}

} // namespace smartstock
