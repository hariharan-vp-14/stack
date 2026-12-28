#include "smartstock/database/migrations/ApplicationSettingsRecursiveTriggerMigration.h"

namespace smartstock {

Migration ApplicationSettingsRecursiveTriggerMigration::migration()
{
    return {
        18,
        QStringLiteral("harden_settings_timestamp_recursive_trigger"),
        {
            QStringLiteral(
                "DROP TRIGGER trg_application_settings_touch_updated_at;"),
            QStringLiteral(
                "CREATE TRIGGER trg_application_settings_touch_updated_at "
                "AFTER UPDATE ON application_settings "
                "WHEN NEW.updated_at=OLD.updated_at "
                "BEGIN "
                "UPDATE application_settings "
                "SET updated_at=CASE "
                "WHEN strftime('%Y-%m-%dT%H:%M:%SZ','now')=OLD.updated_at "
                "THEN strftime('%Y-%m-%dT%H:%M:%SZ',OLD.updated_at,'+1 second') "
                "ELSE strftime('%Y-%m-%dT%H:%M:%SZ','now') END "
                "WHERE key=NEW.key "
                "AND updated_at=OLD.updated_at; "
                "END;")
        }
    };
}

} // namespace smartstock
