#pragma once

#include "smartstock/models/User.h"
#include "smartstock/repositories/RepositoryResult.h"

namespace smartstock {

// Passwords are stored as PBKDF2-HMAC-SHA256 digests with a random salt.
class AuthenticationService
{
public:
    explicit AuthenticationService(QString connectionName = QStringLiteral("smartstock"));
    [[nodiscard]] RepositoryResult<bool> needsAdministrator() const;
    [[nodiscard]] RepositoryResult<User> createFirstAdministrator(
        const QString& fullName, const QString& email, const QString& password) const;
    [[nodiscard]] RepositoryResult<User> authenticate(
        const QString& email, const QString& password) const;
    [[nodiscard]] RepositoryResult<int> createUser(
        const QString& fullName, const QString& email, const QString& password,
        int roleId, bool active = true) const;

    [[nodiscard]] RepositoryResult<void> resetPassword(int userId, const QString& password) const;

private:
    QString m_connectionName;
};

} // namespace smartstock
