#pragma once

#include <QString>

namespace smartstock {

class User
{
public:
    User() = default;
    User(
        int id,
        QString fullName,
        QString email,
        int roleId,
        bool isActive,
        QString createdAt,
        QString updatedAt,
        QString lastLoginAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] const QString& fullName() const;
    [[nodiscard]] const QString& email() const;
    [[nodiscard]] int roleId() const;
    [[nodiscard]] bool isActive() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;
    [[nodiscard]] const QString& lastLoginAt() const;

    void setId(int id);
    void setFullName(QString fullName);
    void setEmail(QString email);
    void setRoleId(int roleId);
    void setIsActive(bool isActive);
    void setCreatedAt(QString createdAt);
    void setUpdatedAt(QString updatedAt);
    void setLastLoginAt(QString lastLoginAt);

private:
    int m_id = 0;
    QString m_fullName;
    QString m_email;
    int m_roleId = 0;
    bool m_isActive = true;
    QString m_createdAt;
    QString m_updatedAt;
    QString m_lastLoginAt;
};

} // namespace smartstock
