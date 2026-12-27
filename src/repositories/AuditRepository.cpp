#include "smartstock/repositories/AuditRepository.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>
namespace smartstock {
AuditRepository::AuditRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<void> AuditRepository::append(int user,const QString& action,
    const QString& entity,int id,const QString& details) const
{
    using R=RepositoryResult<void>;
    QSqlDatabase db=QSqlDatabase::database(m_connectionName,false);
    if (!db.isOpen()) return R::failureResult(QStringLiteral("Database is not open."));
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO audit_logs(user_id,action,entity_type,entity_id,details) VALUES(:user,:action,:entity,:id,:details)"));
    q.bindValue(QStringLiteral(":user"),user>0?QVariant(user):QVariant());
    q.bindValue(QStringLiteral(":action"),action);
    q.bindValue(QStringLiteral(":entity"),entity);
    q.bindValue(QStringLiteral(":id"),id>0?QVariant(id):QVariant());
    q.bindValue(QStringLiteral(":details"),details.isEmpty()?QVariant():QVariant(details));
    if (!q.exec()) return R::failureResult(QStringLiteral("Unable to write audit log: %1").arg(q.lastError().text()));
    return R::successResult();
}
RepositoryResult<QList<AuditEntry>> AuditRepository::findAll() const
{
    using R=RepositoryResult<QList<AuditEntry>>;
    QSqlDatabase db=QSqlDatabase::database(m_connectionName,false);
    if (!db.isOpen()) return R::failureResult(QStringLiteral("Database is not open."));
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT id,user_id,action,entity_type,entity_id,details,created_at FROM audit_logs ORDER BY id DESC")))
        return R::failureResult(q.lastError().text());
    QList<AuditEntry> entries;
    while (q.next()) entries.append({q.value(0).toInt(),q.value(1).toInt(),q.value(2).toString(),
        q.value(3).toString(),q.value(4).toInt(),q.value(5).toString(),q.value(6).toString()});
    return R::successResult(entries);
}
}
