#include "smartstock/services/AccountService.h"

#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AuthorizationService.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <utility>

namespace smartstock {
namespace {

template<typename T, typename Work, typename EntityId>
RepositoryResult<T> auditedAccountMutation(
    const QString& connectionName,
    int actorId,
    const QString& action,
    Work work,
    EntityId entityId)
{
    using Result = RepositoryResult<T>;
    QSqlDatabase database = QSqlDatabase::database(connectionName, false);
    if (!database.isOpen() || !database.transaction()) {
        return Result::failureResult(
            QStringLiteral("Cannot start account transaction."));
    }

    auto rollback = [&database](const QString& error) {
        if (!database.rollback()) {
            return error + QStringLiteral(" Rollback failed: %1")
                .arg(database.lastError().text());
        }
        return error;
    };

    Result result = work();
    if (!result.success) {
        return Result::failureResult(rollback(result.error));
    }

    const auto audit = AuditRepository(connectionName).append(
        actorId,
        action,
        QStringLiteral("USER"),
        entityId(result));
    if (!audit.success) {
        return Result::failureResult(rollback(audit.error));
    }

    if (!database.commit()) {
        return Result::failureResult(rollback(
            QStringLiteral("Cannot commit account transaction: %1")
                .arg(database.lastError().text())));
    }
    return result;
}

}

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
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<int>::failureResult(actor.error);
    }

    const auto role =
        RoleRepository(m_connectionName).findByName(
            QStringLiteral("EMPLOYEE"));
    if (!role.success) {
        return RepositoryResult<int>::failureResult(role.error);
    }

    return auditedAccountMutation<int>(
        m_connectionName,
        actor.value.id(),
        QStringLiteral("CREATE"),
        [&] {
            return AuthenticationService(m_connectionName).createUser(
                fullName, email, password, role.value.id(), isActive);
        },
        [](const RepositoryResult<int>& result) { return result.value; });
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
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<int>::failureResult(actor.error);
    }

    const auto role =
        RoleRepository(m_connectionName).findByName(
            QStringLiteral("ADMIN"));
    if (!role.success) {
        return RepositoryResult<int>::failureResult(role.error);
    }

    return auditedAccountMutation<int>(
        m_connectionName,
        actor.value.id(),
        QStringLiteral("CREATE"),
        [&] {
            return AuthenticationService(m_connectionName).createUser(
                fullName, email, password, role.value.id(), isActive);
        },
        [](const RepositoryResult<int>& result) { return result.value; });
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

    return auditedAccountMutation<void>(
        m_connectionName,
        actor.value.id(),
        QStringLiteral("UPDATE"),
        [&] {
            return UserRepository(m_connectionName).updateUser(
                userId, fullName, email, roleId, isActive);
        },
        [userId](const RepositoryResult<void>&) { return userId; });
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
    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }
    return auditedAccountMutation<void>(
        m_connectionName,
        actor.value.id(),
        QStringLiteral("RESET_PASSWORD"),
        [&] {
            return AuthenticationService(m_connectionName).resetPassword(
                userId, password);
        },
        [userId](const RepositoryResult<void>&) { return userId; });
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
