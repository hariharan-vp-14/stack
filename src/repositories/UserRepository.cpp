#include "smartstock/repositories/UserRepository.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

UserRepository::UserRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> UserRepository::createUser(
    const QString& fullName,
    const QString& email,
    const QString& passwordHash,
    const QString& passwordSalt,
    int roleId,
    bool isActive)
{
    QString validationError;
    if (!validateCreateData(
            fullName,
            email,
            passwordHash,
            passwordSalt,
            roleId,
            validationError)) {
        return RepositoryResult<int>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    RepositoryResult<bool> roleCheck = roleExists(roleId);
    if (!roleCheck.success) {
        return RepositoryResult<int>::failureResult(roleCheck.error);
    }
    if (!roleCheck.value) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("The referenced role does not exist."));
    }

    RepositoryResult<bool> emailCheck =
        emailExists(email);
    if (!emailCheck.success) {
        return RepositoryResult<int>::failureResult(emailCheck.error);
    }
    if (emailCheck.value) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("A user with that email already exists."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO users("
        "full_name, email, password_hash, password_salt, role_id, is_active"
        ") VALUES("
        ":full_name, :email, :password_hash, :password_salt, :role_id, :is_active"
        ");"));
    query.bindValue(QStringLiteral(":full_name"), fullName.trimmed());
    query.bindValue(QStringLiteral(":email"), email.trimmed().toLower());
    query.bindValue(QStringLiteral(":password_hash"), passwordHash);
    query.bindValue(QStringLiteral(":password_salt"), passwordSalt);
    query.bindValue(QStringLiteral(":role_id"), roleId);
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive) ||
            databaseError.contains(
                QStringLiteral("constraint failed"),
                Qt::CaseInsensitive)) {
            if (databaseError.contains(
                    QStringLiteral("email"),
                    Qt::CaseInsensitive)) {
                return RepositoryResult<int>::failureResult(
                    QStringLiteral("A user with that email already exists."));
            }
        }
        if (databaseError.contains(
                QStringLiteral("FOREIGN KEY"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced role does not exist."));
        }
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create user: %1")
                .arg(databaseError));
    }

    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<User> UserRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("User ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, full_name, email, role_id, is_active, "
        "created_at, updated_at, last_login_at "
        "FROM users WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("Failed to retrieve user: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("User was not found."));
    }
    return RepositoryResult<User>::successResult(userFromQuery(query));
}

RepositoryResult<User> UserRepository::findByEmail(
    const QString& email) const
{
    QString validationError;
    if (!validateEmail(email, validationError)) {
        return RepositoryResult<User>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, full_name, email, role_id, is_active, "
        "created_at, updated_at, last_login_at "
        "FROM users WHERE LOWER(email)=LOWER(:email) LIMIT 1;"));
    query.bindValue(QStringLiteral(":email"), email.trimmed());
    if (!query.exec()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("Failed to retrieve user: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<User>::failureResult(
            QStringLiteral("User was not found."));
    }
    return RepositoryResult<User>::successResult(userFromQuery(query));
}

RepositoryResult<std::vector<User>> UserRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<User>>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, full_name, email, role_id, is_active, "
            "created_at, updated_at, last_login_at "
            "FROM users ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<User>>::failureResult(
            QStringLiteral("Failed to retrieve users: %1")
                .arg(query.lastError().text()));
    }

    std::vector<User> users;
    while (query.next()) {
        users.push_back(userFromQuery(query));
    }
    return RepositoryResult<std::vector<User>>::successResult(
        std::move(users));
}

RepositoryResult<std::vector<User>> UserRepository::findByRoleId(
    int roleId) const
{
    if (roleId <= 0) {
        return RepositoryResult<std::vector<User>>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<User>>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, full_name, email, role_id, is_active, "
        "created_at, updated_at, last_login_at "
        "FROM users WHERE role_id=:role_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":role_id"), roleId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<User>>::failureResult(
            QStringLiteral("Failed to retrieve users: %1")
                .arg(query.lastError().text()));
    }

    std::vector<User> users;
    while (query.next()) {
        users.push_back(userFromQuery(query));
    }
    return RepositoryResult<std::vector<User>>::successResult(
        std::move(users));
}

RepositoryResult<void> UserRepository::updateUser(
    int id,
    const QString& fullName,
    const QString& email,
    int roleId,
    bool isActive)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User ID must be greater than zero."));
    }

    QString validationError;
    if (!validateUpdateData(fullName, email, roleId, validationError)) {
        return RepositoryResult<void>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    RepositoryResult<User> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    RepositoryResult<bool> roleCheck = roleExists(roleId);
    if (!roleCheck.success) {
        return RepositoryResult<void>::failureResult(roleCheck.error);
    }
    if (!roleCheck.value) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("The referenced role does not exist."));
    }

    QSqlQuery duplicateQuery(database);
    duplicateQuery.prepare(QStringLiteral(
        "SELECT 1 FROM users "
        "WHERE LOWER(email)=LOWER(:email) AND id<>:id LIMIT 1;"));
    duplicateQuery.bindValue(QStringLiteral(":email"), email.trimmed());
    duplicateQuery.bindValue(QStringLiteral(":id"), id);
    if (!duplicateQuery.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to check user email: %1")
                .arg(duplicateQuery.lastError().text()));
    }
    if (duplicateQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("A user with that email already exists."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE users SET "
        "full_name=:full_name, email=:email, role_id=:role_id, "
        "is_active=:is_active, "
        "updated_at=:updated_at "
        "WHERE id=:id;"));
    query.bindValue(QStringLiteral(":full_name"), fullName.trimmed());
    query.bindValue(QStringLiteral(":email"), email.trimmed().toLower());
    query.bindValue(QStringLiteral(":role_id"), roleId);
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive) ||
            databaseError.contains(
                QStringLiteral("email"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A user with that email already exists."));
        }
        if (databaseError.contains(
                QStringLiteral("FOREIGN KEY"),
                Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced role does not exist."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update user: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> UserRepository::deleteUser(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    RepositoryResult<User> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM users WHERE id=:id;"));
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
                QStringLiteral("User cannot be deleted because it is referenced by other records."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete user: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("User was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> UserRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("User ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM users WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check user: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> UserRepository::emailExists(
    const QString& email) const
{
    QString validationError;
    if (!validateEmail(email, validationError)) {
        return RepositoryResult<bool>::failureResult(validationError);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM users "
        "WHERE LOWER(email)=LOWER(:email) LIMIT 1;"));
    query.bindValue(QStringLiteral(":email"), email.trimmed());
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check user email: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

bool UserRepository::validateCreateData(
    const QString& fullName,
    const QString& email,
    const QString& passwordHash,
    const QString& passwordSalt,
    int roleId,
    QString& error) const
{
    if (fullName.trimmed().isEmpty()) {
        error = QStringLiteral("Full name is required.");
        return false;
    }
    if (!validateEmail(email, error)) {
        return false;
    }
    if (passwordHash.isEmpty()) {
        error = QStringLiteral("Password hash is required.");
        return false;
    }
    if (passwordSalt.isEmpty()) {
        error = QStringLiteral("Password salt is required.");
        return false;
    }
    if (roleId <= 0) {
        error = QStringLiteral("Role ID must be greater than zero.");
        return false;
    }
    return true;
}

bool UserRepository::validateUpdateData(
    const QString& fullName,
    const QString& email,
    int roleId,
    QString& error) const
{
    if (fullName.trimmed().isEmpty()) {
        error = QStringLiteral("Full name is required.");
        return false;
    }
    if (!validateEmail(email, error)) {
        return false;
    }
    if (roleId <= 0) {
        error = QStringLiteral("Role ID must be greater than zero.");
        return false;
    }
    return true;
}

bool UserRepository::validateEmail(
    const QString& email,
    QString& error) const
{
    const QString normalized = email.trimmed();
    if (normalized.isEmpty()) {
        error = QStringLiteral("Email is required.");
        return false;
    }

    static const QRegularExpression emailPattern(
        QStringLiteral(
            "^[A-Z0-9.!#$%&'*+/=?^_`{|}~-]+@[A-Z0-9-]+(?:\\.[A-Z0-9-]+)+$"),
        QRegularExpression::CaseInsensitiveOption);
    if (!emailPattern.match(normalized).hasMatch()) {
        error = QStringLiteral("Email format is invalid.");
        return false;
    }
    return true;
}

RepositoryResult<bool> UserRepository::roleExists(int roleId) const
{
    if (roleId <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Role ID must be greater than zero."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("User repository database connection is not open."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM roles WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), roleId);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate role: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

User UserRepository::userFromQuery(const QSqlQuery& query) const
{
    return User(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).toString(),
        query.value(3).toInt(),
        query.value(4).toInt() == 1,
        query.value(5).toString(),
        query.value(6).toString(),
        query.value(7).isNull()
            ? QString()
            : query.value(7).toString());
}

} // namespace smartstock
