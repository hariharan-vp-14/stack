#pragma once

#include "smartstock/models/Role.h"
#include "smartstock/models/User.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <vector>

namespace smartstock {

class AuthorizationService;

class AccountService
{
public:
    explicit AccountService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<User> createFirstAdministrator(
        const QString& fullName,
        const QString& email,
        const QString& password);
    [[nodiscard]] RepositoryResult<int> createEmployee(
        const QString& fullName,
        const QString& email,
        const QString& password,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<int> createAdministrator(
        const QString& fullName,
        const QString& email,
        const QString& password,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<void> updateAccount(
        int userId,
        const QString& fullName,
        const QString& email,
        int roleId,
        bool isActive);
    [[nodiscard]] RepositoryResult<void> resetPassword(
        int userId,
        const QString& password);
    [[nodiscard]] RepositoryResult<User> findById(int userId) const;
    [[nodiscard]] RepositoryResult<std::vector<User>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Role>> findRoles() const;

private:
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
