#pragma once

#include "smartstock/models/Role.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class RoleRepository
{
public:
    explicit RoleRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createRole(
        const QString& name,
        const QString& description);
    [[nodiscard]] RepositoryResult<Role> findById(int id) const;
    [[nodiscard]] RepositoryResult<Role> findByName(
        const QString& name) const;
    [[nodiscard]] RepositoryResult<std::vector<Role>> findAll() const;
    [[nodiscard]] RepositoryResult<void> updateRole(
        int id,
        const QString& name,
        const QString& description);
    [[nodiscard]] RepositoryResult<void> deleteRole(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;

private:
    [[nodiscard]] bool validateRoleName(
        const QString& name,
        QString& error) const;
    [[nodiscard]] bool isProtectedSystemRole(
        const QString& name) const;
    [[nodiscard]] Role roleFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
