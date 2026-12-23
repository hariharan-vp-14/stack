#pragma once

#include "smartstock/models/Category.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class CategoryRepository
{
public:
    explicit CategoryRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createCategory(
        const QString& name,
        const QString& description,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<Category> findById(int id) const;
    [[nodiscard]] RepositoryResult<Category> findByName(
        const QString& name) const;
    [[nodiscard]] RepositoryResult<std::vector<Category>> findAll() const;
    [[nodiscard]] RepositoryResult<void> updateCategory(
        int id,
        const QString& name,
        const QString& description,
        bool isActive);
    [[nodiscard]] RepositoryResult<void> deleteCategory(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;
    [[nodiscard]] RepositoryResult<bool> nameExists(
        const QString& name) const;

private:
    [[nodiscard]] bool validateName(
        const QString& name,
        QString& error) const;
    [[nodiscard]] Category categoryFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
