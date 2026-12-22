#pragma once

#include <QString>
#include <QtSql/QSqlDatabase>

namespace smartstock {

class DatabaseManager
{
public:
    explicit DatabaseManager(
        QString connectionName = QStringLiteral("smartstock"));
    DatabaseManager(
        QString connectionName,
        QString databaseFilePath);
    ~DatabaseManager();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    bool open();
    void close();
    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] QString databasePath() const;
    [[nodiscard]] QString lastError() const;

private:
    bool configureSqlite();
    [[nodiscard]] QString sqliteErrorMessage(
        const QSqlDatabase& database,
        const QString& operation) const;

    QString m_connectionName;
    QString m_databasePath;
    QString m_lastError;
    QSqlDatabase m_database;
};

} // namespace smartstock
