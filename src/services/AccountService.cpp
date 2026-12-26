#include "smartstock/services/AccountService.h"

#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

AccountService::AccountService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<User> AccountService::createFirstAdministrator(
    const QString& fullName,
    const QString& email,
    const QString& password)
{
    AuthenticationService authentication(m_connectionName);
    return authentication.createFirstAdministrator(
        fullName,
        email,
        password);
}

RepositoryResult<int> AccountService::createEmployee(
    const QString& fullName,
    const QString& email,
    const QString& password,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }

    const auto role =
        RoleRepository(m_connectionName).findByName(
            QStringLiteral("EMPLOYEE"));
    if (!role.success) {
        return RepositoryResult<int>::failureResult(role.error);
    }

    return AuthenticationService(
        m_connectionName).createUser(
            fullName,
            email,
            password,
            role.value.id(),
            isActive);
}

RepositoryResult<int> AccountService::createAdministrator(
    const QString& fullName,
    const QString& email,
    const QString& password,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }

    const auto role =
        RoleRepository(m_connectionName).findByName(
            QStringLiteral("ADMIN"));
    if (!role.success) {
        return RepositoryResult<int>::failureResult(role.error);
    }

    return AuthenticationService(
        m_connectionName).createUser(
            fullName,
            email,
            password,
            role.value.id(),
            isActive);
}

RepositoryResult<void> AccountService::updateAccount(
    int userId,
    const QString& fullName,
    const QString& email,
    int roleId,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }

    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    if (actor.value.id() == userId) {
        const auto existing =
            UserRepository(m_connectionName).findById(userId);
        if (!existing.success) {
            return RepositoryResult<void>::failureResult(existing.error);
        }
        if (!isActive ||
            existing.value.roleId() != roleId) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral(
                    "You cannot deactivate or change the role of "
                    "your signed-in account."));
        }
    }

    const auto role =
        RoleRepository(m_connectionName).findById(roleId);
    if (!role.success) {
        return RepositoryResult<void>::failureResult(role.error);
    }
    if (role.value.name() != QStringLiteral("ADMIN") &&
        role.value.name() != QStringLiteral("EMPLOYEE")) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Unsupported role."));
    }

    return UserRepository(m_connectionName).updateUser(
        userId,
        fullName,
        email,
        roleId,
        isActive);
}

RepositoryResult<void> AccountService::resetPassword(
    int userId,
    const QString& password)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    return AuthenticationService(
        m_connectionName).resetPassword(
            userId,
            password);
}

RepositoryResult<User> AccountService::findById(int userId) const
{
    return UserRepository(m_connectionName).findById(userId);
}

RepositoryResult<std::vector<User>> AccountService::findAll() const
{
    return UserRepository(m_connectionName).findAll();
}

RepositoryResult<std::vector<Role>> AccountService::findRoles() const
{
    return RoleRepository(m_connectionName).findAll();
}

} // namespace smartstock
