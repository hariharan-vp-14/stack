#pragma once
#include "smartstock/repositories/RepositoryResult.h"
#include <QList>
namespace smartstock {
struct AuditEntry {
    int id=0;
    int userId=0;
    QString action;
    QString entityType;
    int entityId=0;
    QString details;
    QString createdAt;
};
class AuditRepository {
public:
    [[nodiscard]] RepositoryResult<void> append(int userId,const QString& action,
        const QString& entityType,int entityId,const QString& details={}) const;
    [[nodiscard]] RepositoryResult<QList<AuditEntry>> findAll() const;
};
}
