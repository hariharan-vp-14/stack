#include "smartstock/models/AuditLog.h"

#include <utility>

namespace smartstock {

AuditLog::AuditLog(
    int id,
    int userId,
    QString action,
    QString entityType,
    int entityId,
    QString previousValue,
    QString newValue,
    QString details,
    QString createdAt)
    : m_id(id),
      m_userId(userId),
      m_action(std::move(action)),
      m_entityType(std::move(entityType)),
      m_entityId(entityId),
      m_previousValue(std::move(previousValue)),
      m_newValue(std::move(newValue)),
      m_details(std::move(details)),
      m_createdAt(std::move(createdAt))
{
}

int AuditLog::id() const { return m_id; }
int AuditLog::userId() const { return m_userId; }
const QString& AuditLog::action() const { return m_action; }
const QString& AuditLog::entityType() const { return m_entityType; }
int AuditLog::entityId() const { return m_entityId; }
const QString& AuditLog::previousValue() const { return m_previousValue; }
const QString& AuditLog::newValue() const { return m_newValue; }
const QString& AuditLog::details() const { return m_details; }
const QString& AuditLog::createdAt() const { return m_createdAt; }

} // namespace smartstock
