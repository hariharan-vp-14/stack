#include "smartstock/services/AuthorizationService.h"

#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"

#include <utility>

namespace smartstock {

AuthorizationService::AuthorizationService(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<User> AuthorizationService::establishSession(
    const User& user)
{
    if (user.id() <= 0) {
        clearSession();
        return RepositoryResult<User>::failureResult(
            QStringLiteral("Invalid actor ID."));
    }

    const auto actor =
        UserRepository(m_connectionName).findById(user.id());
    if (!actor.success) {
        clearSession();
        return RepositoryResult<User>::failureResult(actor.error);
    }
    if (!actor.value.isActive()) {
        clearSession();
        return RepositoryResult<User>::failureResult(
            QStringLiteral("The authenticated actor is inactive."));
    }

    const auto role =
        RoleRepository(m_connectionName).findById(actor.value.roleId());
    if (!role.success) {
        clearSession();
        return RepositoryResult<User>::failureResult(role.error);
    }
    if (role.value.name() != QStringLiteral("ADMIN") &&
        role.value.name() != QStringLiteral("EMPLOYEE")) {
        clearSession();
        return RepositoryResult<User>::failureResult(
            QStringLiteral("The authenticated actor has an unsupported role."));
    }

    m_actorId = actor.value.id();
    return RepositoryResult<User>::successResult(actor.value);
}

void AuthorizationService::clearSession()
{
    m_actorId = 0;
}

bool AuthorizationService::hasSession() const
{
    return currentActor().success;
}

RepositoryResult<User> AuthorizationService::currentActor() const
{
    if (m_actorId <= 0) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("No authenticated actor."));
    }

    const auto actor =
        UserRepository(m_connectionName).findById(m_actorId);
    if (!actor.success) {
        return RepositoryResult<User>::failureResult(actor.error);
    }
    if (!actor.value.isActive()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("The authenticated actor is inactive."));
    }
    return RepositoryResult<User>::successResult(actor.value);
}

RepositoryResult<Role> AuthorizationService::currentRole() const
{
    const auto actor = currentActor();
    if (!actor.success) {
        return RepositoryResult<Role>::failureResult(actor.error);
    }

    const auto role =
        RoleRepository(m_connectionName).findById(actor.value.roleId());
    if (!role.success) {
        return RepositoryResult<Role>::failureResult(role.error);
    }
    if (role.value.name() != QStringLiteral("ADMIN") &&
        role.value.name() != QStringLiteral("EMPLOYEE")) {
        return RepositoryResult<Role>::failureResult(
            QStringLiteral("The authenticated actor has an unsupported role."));
    }
    return RepositoryResult<Role>::successResult(role.value);
}

RepositoryResult<bool> AuthorizationService::isAdministrator() const
{
    const auto role = currentRole();
    if (!role.success) {
        return RepositoryResult<bool>::failureResult(role.error);
    }
    return RepositoryResult<bool>::successResult(
        role.value.name() == QStringLiteral("ADMIN"));
}

RepositoryResult<bool> AuthorizationService::isEmployee() const
{
    const auto role = currentRole();
    if (!role.success) {
        return RepositoryResult<bool>::failureResult(role.error);
    }
    return RepositoryResult<bool>::successResult(
        role.value.name() == QStringLiteral("EMPLOYEE"));
}

RepositoryResult<void> AuthorizationService::requireAuthenticated() const
{
    const auto actor = currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> AuthorizationService::requireActor(int actorId) const
{
    if (actorId <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("A valid actor ID is required."));
    }

    const auto actor = currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    if (actor.value.id() != actorId) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Actor does not match the active session."));
    }
    const auto role = currentRole();
    if (!role.success) {
        return RepositoryResult<void>::failureResult(role.error);
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> AuthorizationService::requireAdministrator() const
{
    const auto administrator = isAdministrator();
    if (!administrator.success) {
        return RepositoryResult<void>::failureResult(
            administrator.error);
    }
    if (!administrator.value) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Administrator privileges are required."));
    }
    return RepositoryResult<void>::successResult();
}

} // namespace smartstock
