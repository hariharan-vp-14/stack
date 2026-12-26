#pragma once
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

namespace smartstock {
// Savepoints allow repository operations to participate in a larger transaction.
inline bool beginRepositorySavepoint(QSqlDatabase& db)
{
    QSqlQuery q(db);
    return q.exec(QStringLiteral("SAVEPOINT repository_operation"));
}
inline bool releaseRepositorySavepoint(QSqlDatabase& db)
{
    QSqlQuery q(db);
    return q.exec(QStringLiteral("RELEASE SAVEPOINT repository_operation"));
}
inline bool rollbackRepositorySavepoint(QSqlDatabase& db, QString& error)
{
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("ROLLBACK TO SAVEPOINT repository_operation"))) {
        error = q.lastError().text();
        return false;
    }
    if (!q.exec(QStringLiteral("RELEASE SAVEPOINT repository_operation"))) {
        error = q.lastError().text();
        return false;
    }
    return true;
}
}
