#include "smartstock/database/migrations/RolesAndUsersMigration.h"

namespace smartstock {

Migration RolesAndUsersMigration::migration()
{
    return {
        1,
        QStringLiteral("create_roles_and_users"),
        {
            QStringLiteral(
                "CREATE TABLE roles ("
                "id INTEGER PRIMARY KEY,"
                "name TEXT NOT NULL UNIQUE,"
                "description TEXT,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "CHECK (name IN ('ADMIN', 'EMPLOYEE'))"
                ");"),
            QStringLiteral(
                "INSERT INTO roles(name, description) "
                "VALUES ('ADMIN', 'Complete application access'), "
                "('EMPLOYEE', 'Permitted employee application access');"),
            QStringLiteral(
                "CREATE TABLE users ("
                "id INTEGER PRIMARY KEY,"
                "full_name TEXT NOT NULL,"
                "email TEXT NOT NULL UNIQUE,"
                "password_hash TEXT NOT NULL,"
                "password_salt TEXT NOT NULL,"
                "role_id INTEGER NOT NULL,"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1)),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "last_login_at TEXT,"
                "FOREIGN KEY(role_id) REFERENCES roles(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_users_role_id ON users(role_id);"),
            QStringLiteral(
                "CREATE INDEX idx_users_is_active ON users(is_active);"),
            QStringLiteral(
                "CREATE INDEX idx_users_email ON users(email);")
        }
    };
}

} // namespace smartstock
