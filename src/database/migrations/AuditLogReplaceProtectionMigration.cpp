#include "smartstock/database/migrations/AuditLogReplaceProtectionMigration.h"

namespace smartstock {

Migration AuditLogReplaceProtectionMigration::migration()
{
    return {
        17,
        QStringLiteral("protect_audit_logs_from_replace"),
        {
            QStringLiteral(
                "CREATE TRIGGER trg_audit_logs_prevent_replace "
                "BEFORE INSERT ON audit_logs "
                "WHEN EXISTS("
                "SELECT 1 FROM audit_logs WHERE id=NEW.id"
                ") "
                "BEGIN "
                "SELECT RAISE(ABORT, 'audit logs cannot be replaced'); "
                "END;")
        }
    };
}

} // namespace smartstock
