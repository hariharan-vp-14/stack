#include "smartstock/repositories/CategoryRepository.h"

#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

CategoryRepository::CategoryRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> CategoryRepository::createCategory(
    const QString& name,
    const QString& description,
    bool isActive)
{
    QString validationError;
    if (!validateName(name, validationError)) {
        return RepositoryResult<int>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    RepositoryResult<bool> duplicate = nameExists(name);
    if (!duplicate.success) {
        return RepositoryResult<int>::failureResult(duplicate.error);
    }
    if (duplicate.value) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("A category with that name already exists."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO categories(name, description, is_active) "
        "VALUES(:name, :description, :is_active);"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed().isEmpty()
            ? QVariant()
            : description.trimmed());
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("A category with that name already exists."));
        }
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create category: %1")
                .arg(databaseError));
    }

    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Category> CategoryRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, is_active, created_at, updated_at "
        "FROM categories WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Failed to retrieve category: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Category was not found."));
    }
    return RepositoryResult<Category>::successResult(
        categoryFromQuery(query));
}

RepositoryResult<Category> CategoryRepository::findByName(
    const QString& name) const
{
    QString validationError;
    if (!validateName(name, validationError)) {
        return RepositoryResult<Category>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, name, description, is_active, created_at, updated_at "
        "FROM categories WHERE name=:name LIMIT 1;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    if (!query.exec()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Failed to retrieve category: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Category>::failureResult(
            QStringLiteral("Category was not found."));
    }
    return RepositoryResult<Category>::successResult(
        categoryFromQuery(query));
}

RepositoryResult<std::vector<Category>> CategoryRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Category>>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, name, description, is_active, created_at, updated_at "
            "FROM categories ORDER BY name ASC;"))) {
        return RepositoryResult<std::vector<Category>>::failureResult(
            QStringLiteral("Failed to retrieve categories: %1")
                .arg(query.lastError().text()));
    }

    std::vector<Category> categories;
    while (query.next()) {
        categories.push_back(categoryFromQuery(query));
    }
    return RepositoryResult<std::vector<Category>>::successResult(
        std::move(categories));
}

RepositoryResult<void> CategoryRepository::updateCategory(
    int id,
    const QString& name,
    const QString& description,
    bool isActive)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }

    QString validationError;
    if (!validateName(name, validationError)) {
        return RepositoryResult<void>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    RepositoryResult<Category> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    QSqlQuery duplicateQuery(database);
    duplicateQuery.prepare(QStringLiteral(
        "SELECT 1 FROM categories "
        "WHERE name=:name AND id<>:id LIMIT 1;"));
    duplicateQuery.bindValue(QStringLiteral(":name"), name.trimmed());
    duplicateQuery.bindValue(QStringLiteral(":id"), id);
    if (!duplicateQuery.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to check category name: %1")
                .arg(duplicateQuery.lastError().text()));
    }
    if (duplicateQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("A category with that name already exists."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE categories SET "
        "name=:name, description=:description, is_active=:is_active, "
        "updated_at=:updated_at "
        "WHERE id=:id;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed().isEmpty()
            ? QVariant()
            : description.trimmed());
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A category with that name already exists."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update category: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> CategoryRepository::deleteCategory(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    RepositoryResult<Category> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM categories WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("FOREIGN KEY"),
                Qt::CaseInsensitive) ||
            databaseError.contains(
                QStringLiteral("constraint failed"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Category cannot be deleted because it is referenced by products."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete category: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Category was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> CategoryRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM categories WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check category: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> CategoryRepository::nameExists(
    const QString& name) const
{
    QString validationError;
    if (!validateName(name, validationError)) {
        return RepositoryResult<bool>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Category repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM categories WHERE name=:name LIMIT 1;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check category name: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

bool CategoryRepository::validateName(
    const QString& name,
    QString& error) const
{
    if (name.trimmed().isEmpty()) {
        error = QStringLiteral("Category name is required.");
        return false;
    }
    return true;
}

Category CategoryRepository::categoryFromQuery(
    const QSqlQuery& query) const
{
    return Category(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).isNull()
            ? QString()
            : query.value(2).toString(),
        query.value(3).toInt() == 1,
        query.value(4).toString(),
        query.value(5).toString());
}

} // namespace smartstock
