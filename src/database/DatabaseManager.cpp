#include "smartstock/database/DatabaseManager.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <QVariant>
#include <utility>

namespace smartstock {

DatabaseManager::DatabaseManager(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
    const QString appDataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_databasePath = QDir(appDataDirectory).filePath(
        QStringLiteral("SmartStock.db"));
}

DatabaseManager::DatabaseManager(
    QString connectionName,
    QString databaseFilePath)
    : m_connectionName(std::move(connectionName))
{
    m_databasePath = std::move(databaseFilePath);
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::open()
{
    m_lastError.clear();

    if (isOpen()) {
        return true;
    }

    QDir directory = QDir(QFileInfo(m_databasePath).absolutePath());
    if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
        m_lastError = QStringLiteral(
            "Unable to create the application data directory: %1")
                          .arg(directory.absolutePath());
        return false;
    }

    if (QSqlDatabase::contains(m_connectionName)) {
        m_database = QSqlDatabase::database(m_connectionName, false);
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }

    m_database = QSqlDatabase::addDatabase(
        QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_databasePath);

    if (!m_database.open()) {
        m_lastError = sqliteErrorMessage(m_database, QStringLiteral("open"));
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    if (!configureSqlite()) {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    return true;
}

void DatabaseManager::close()
{
    if (m_database.isValid()) {
        m_database.close();
    }
    m_database = QSqlDatabase();

    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_lastError.clear();
}

bool DatabaseManager::isOpen() const
{
    return m_database.isValid() && m_database.isOpen();
}

QString DatabaseManager::databasePath() const
{
    return m_databasePath;
}

QString DatabaseManager::lastError() const
{
    return m_lastError;
}

bool DatabaseManager::configureSqlite()
{
    QSqlQuery pragmaQuery(m_database);

    if (!pragmaQuery.exec(QStringLiteral("PRAGMA foreign_keys = ON;"))) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("enable foreign key enforcement"));
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA recursive_triggers = ON;"))) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("enable recursive trigger enforcement"));
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA recursive_triggers;")) ||
        !pragmaQuery.next() ||
        pragmaQuery.value(0).toInt() != 1) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("verify recursive trigger enforcement"));
        if (!m_database.lastError().isValid()) {
            m_lastError = QStringLiteral(
                "SQLite recursive trigger verification returned an unexpected value.");
        }
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA foreign_keys;")) ||
        !pragmaQuery.next() ||
        pragmaQuery.value(0).toInt() != 1) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("verify foreign key enforcement"));
        if (m_database.lastError().isValid()) {
            m_lastError = sqliteErrorMessage(
                m_database, QStringLiteral("verify foreign key enforcement"));
        } else {
            m_lastError = QStringLiteral(
                "SQLite foreign key verification returned an unexpected value.");
        }
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA busy_timeout = 5000;"))) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("set busy timeout"));
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA busy_timeout;")) ||
        !pragmaQuery.next() ||
        pragmaQuery.value(0).toInt() != 5000) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("verify busy timeout"));
        if (m_database.lastError().isValid()) {
            m_lastError = sqliteErrorMessage(
                m_database, QStringLiteral("verify busy timeout"));
        } else {
            m_lastError = QStringLiteral(
                "SQLite busy timeout verification returned an unexpected value.");
        }
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA journal_mode = WAL;"))) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("enable WAL journal mode"));
        return false;
    }

    pragmaQuery.finish();
    if (!pragmaQuery.exec(QStringLiteral("PRAGMA journal_mode;")) ||
        !pragmaQuery.next()) {
        m_lastError = sqliteErrorMessage(
            m_database, QStringLiteral("verify WAL journal mode"));
        return false;
    }

    if (pragmaQuery.value(0).toString().compare(
            QStringLiteral("wal"), Qt::CaseInsensitive) != 0) {
        m_lastError = QStringLiteral(
            "SQLite WAL verification failed: journal mode is '%1'.")
                          .arg(pragmaQuery.value(0).toString());
        return false;
    }

    return true;
}

QString DatabaseManager::sqliteErrorMessage(
    const QSqlDatabase& database,
    const QString& operation) const
{
    const QSqlError error = database.lastError();
    if (error.isValid()) {
        return QStringLiteral("Failed to %1: %2")
            .arg(operation, error.text());
    }
    return QStringLiteral("Failed to %1.").arg(operation);
}

} // namespace smartstock
