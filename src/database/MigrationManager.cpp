#include "smartstock/database/MigrationManager.h"

#include <QDateTime>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <algorithm>
#include <unordered_set>
#include <utility>

namespace smartstock {

MigrationManager::MigrationManager(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

bool MigrationManager::initialize()
{
    m_lastError.clear();
    return ensureSchemaMigrationsTable();
}

int MigrationManager::currentVersion() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return 0;
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT COALESCE(MAX(version), 0) FROM schema_migrations;")) ||
        !query.next()) {
        return 0;
    }
    return query.value(0).toInt();
}

std::vector<int> MigrationManager::pendingMigrations(
    const std::vector<Migration>& migrations) const
{
    std::vector<int> pending;
    for (const Migration& migration : migrations) {
        if (!migrationIsApplied(migration.version)) {
            pending.push_back(migration.version);
        }
    }

    std::sort(pending.begin(), pending.end());
    pending.erase(std::unique(pending.begin(), pending.end()), pending.end());
    return pending;
}

bool MigrationManager::isMigrationApplied(int version) const
{
    return migrationIsApplied(version);
}

bool MigrationManager::applyMigrations(
    const std::vector<Migration>& migrations)
{
    m_lastError.clear();

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        m_lastError = QStringLiteral(
            "The named SQLite connection '%1' is not open.")
                          .arg(m_connectionName);
        return false;
    }

    std::vector<Migration> orderedMigrations = migrations;
    std::sort(
        orderedMigrations.begin(),
        orderedMigrations.end(),
        [](const Migration& left, const Migration& right) {
            return left.version < right.version;
        });

    std::unordered_set<int> versions;
    for (const Migration& migration : orderedMigrations) {
        if (migration.version <= 0) {
            m_lastError = QStringLiteral(
                "Migration versions must be positive integers.");
            return false;
        }
        if (migration.name.trimmed().isEmpty()) {
            m_lastError = QStringLiteral(
                "Migration version %1 has no name.")
                              .arg(migration.version);
            return false;
        }
        if (!versions.insert(migration.version).second) {
            m_lastError = QStringLiteral(
                "Duplicate migration version %1.")
                              .arg(migration.version);
            return false;
        }
    }

    if (!ensureSchemaMigrationsTable()) {
        return false;
    }

    for (const Migration& migration : orderedMigrations) {
        if (migrationIsApplied(migration.version)) {
            continue;
        }
        if (!applyMigration(migration)) {
            return false;
        }
    }

    return true;
}

QString MigrationManager::lastError() const
{
    return m_lastError;
}

bool MigrationManager::ensureSchemaMigrationsTable()
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        m_lastError = QStringLiteral(
            "The named SQLite connection '%1' is not open.")
                          .arg(m_connectionName);
        return false;
    }

    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS schema_migrations ("
            "version INTEGER PRIMARY KEY,"
            "name TEXT NOT NULL,"
            "applied_at TEXT NOT NULL"
            ");"))) {
        m_lastError = QStringLiteral(
            "Failed to create schema_migrations: %1")
                          .arg(query.lastError().text());
        return false;
    }
    return true;
}

bool MigrationManager::migrationIsApplied(int version) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return false;
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM schema_migrations WHERE version = :version LIMIT 1;"));
    query.bindValue(QStringLiteral(":version"), version);
    if (!query.exec()) {
        return false;
    }
    return query.next();
}

bool MigrationManager::applyMigration(const Migration& migration)
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        m_lastError = QStringLiteral(
            "The named SQLite connection '%1' is not open.")
                          .arg(m_connectionName);
        return false;
    }

    if (!database.transaction()) {
        m_lastError = QStringLiteral(
            "Failed to start migration %1 transaction: %2")
                          .arg(migration.version)
                          .arg(database.lastError().text());
        return false;
    }

    for (const QString& statement : migration.statements) {
        QSqlQuery query(database);
        if (!query.exec(statement)) {
            m_lastError = QStringLiteral(
                "Migration %1 ('%2') failed: %3")
                              .arg(migration.version)
                              .arg(migration.name, query.lastError().text());
            database.rollback();
            return false;
        }
    }

    if (!recordMigration(migration)) {
        database.rollback();
        return false;
    }

    if (!database.commit()) {
        m_lastError = QStringLiteral(
            "Failed to commit migration %1 ('%2'): %3")
                          .arg(migration.version)
                          .arg(migration.name, database.lastError().text());
        database.rollback();
        return false;
    }

    return true;
}

bool MigrationManager::recordMigration(const Migration& migration)
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO schema_migrations(version, name, applied_at) "
        "VALUES (:version, :name, :applied_at);"));
    query.bindValue(QStringLiteral(":version"), migration.version);
    query.bindValue(QStringLiteral(":name"), migration.name);
    query.bindValue(
        QStringLiteral(":applied_at"),
        QDateTime::currentDateTimeUtc().toString(
            Qt::ISODateWithMs));

    if (!query.exec()) {
        m_lastError = QStringLiteral(
            "Failed to record migration %1 ('%2'): %3")
                          .arg(migration.version)
                          .arg(migration.name, query.lastError().text());
        return false;
    }
    return true;
}

} // namespace smartstock
