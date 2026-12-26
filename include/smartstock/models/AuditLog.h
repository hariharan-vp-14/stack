#pragma once

#include <QString>

namespace smartstock {

class AuditLog
{
public:
    AuditLog() = default;
    AuditLog(
        int id,
        int userId,
        QString action,
        QString entityType,
        int entityId,
        QString previousValue,
        QString newValue,
        QString details,
        QString createdAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int userId() const;
    [[nodiscard]] const QString& action() const;
    [[nodiscard]] const QString& entityType() const;
    [[nodiscard]] int entityId() const;
    [[nodiscard]] const QString& previousValue() const;
    [[nodiscard]] const QString& newValue() const;
    [[nodiscard]] const QString& details() const;
    [[nodiscard]] const QString& createdAt() const;

private:
    int m_id = 0;
    int m_userId = 0;
    QString m_action;
    QString m_entityType;
    int m_entityId = 0;
    QString m_previousValue;
    QString m_newValue;
    QString m_details;
    QString m_createdAt;
};

} // namespace smartstock
