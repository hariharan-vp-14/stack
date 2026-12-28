#pragma once

#include "smartstock/models/Role.h"
#include "smartstock/models/User.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>

namespace smartstock {

class AuthorizationService
{
public:
    explicit AuthorizationService(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<User> establishSession(
        const User& user);
    void clearSession();

    [[nodiscard]] bool hasSession() const;
    [[nodiscard]] RepositoryResult<User> currentActor() const;
    [[nodiscard]] RepositoryResult<Role> currentRole() const;
    [[nodiscard]] RepositoryResult<bool> isAdministrator() const;
    [[nodiscard]] RepositoryResult<bool> isEmployee() const;
    [[nodiscard]] RepositoryResult<void> requireAuthenticated() const;
    [[nodiscard]] RepositoryResult<void> requireActor(int actorId) const;
    [[nodiscard]] RepositoryResult<void> requireAdministrator() const;

private:
    QString m_connectionName;
    int m_actorId = 0;
};

} // namespace smartstock
