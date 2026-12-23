#pragma once

#include "smartstock/models/User.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class UserRepository
{
public:
    explicit UserRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createUser(
        const QString& fullName,
        const QString& email,
        const QString& passwordHash,
        const QString& passwordSalt,
        int roleId,
        bool isActive = true);

    [[nodiscard]] RepositoryResult<User> findById(int id) const;
    [[nodiscard]] RepositoryResult<User> findByEmail(
        const QString& email) const;
    [[nodiscard]] RepositoryResult<std::vector<User>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<User>> findByRoleId(
        int roleId) const;

    [[nodiscard]] RepositoryResult<void> updateUser(
        int id,
        const QString& fullName,
        const QString& email,
        int roleId,
        bool isActive);

    [[nodiscard]] RepositoryResult<void> deleteUser(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;
    [[nodiscard]] RepositoryResult<bool> emailExists(
        const QString& email) const;

private:
    [[nodiscard]] bool validateCreateData(
        const QString& fullName,
        const QString& email,
        const QString& passwordHash,
        const QString& passwordSalt,
        int roleId,
        QString& error) const;
    [[nodiscard]] bool validateUpdateData(
        const QString& fullName,
        const QString& email,
        int roleId,
        QString& error) const;
    [[nodiscard]] bool validateEmail(
        const QString& email,
        QString& error) const;
    [[nodiscard]] RepositoryResult<bool> roleExists(int roleId) const;
    [[nodiscard]] User userFromQuery(const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
