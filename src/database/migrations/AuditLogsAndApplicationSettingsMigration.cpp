#include "smartstock/database/migrations/AuditLogsAndApplicationSettingsMigration.h"

namespace smartstock {

Migration AuditLogsAndApplicationSettingsMigration::migration()
{
    return {
        10,
        QStringLiteral("create_audit_logs_and_application_settings"),
        {
            QStringLiteral(
                "CREATE TABLE audit_logs ("
                "id INTEGER PRIMARY KEY,"
                "user_id INTEGER,"
                "action TEXT NOT NULL,"
                "entity_type TEXT NOT NULL,"
                "entity_id INTEGER,"
                "previous_value TEXT,"
                "new_value TEXT,"
                "details TEXT,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(user_id) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "CHECK (length(trim(action)) > 0),"
                "CHECK (length(trim(entity_type)) > 0),"
                "CHECK ((previous_value IS NULL OR length(previous_value) >= 0)"
                " AND (new_value IS NULL OR length(new_value) >= 0))"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_audit_logs_user_id "
                "ON audit_logs(user_id);"),
            QStringLiteral(
                "CREATE INDEX idx_audit_logs_action "
                "ON audit_logs(action);"),
            QStringLiteral(
                "CREATE INDEX idx_audit_logs_entity "
                "ON audit_logs(entity_type, entity_id);"),
            QStringLiteral(
                "CREATE INDEX idx_audit_logs_created_at "
                "ON audit_logs(created_at);"),
            QStringLiteral(
                "CREATE TRIGGER trg_audit_logs_prevent_update "
                "BEFORE UPDATE ON audit_logs "
                "BEGIN "
                "SELECT RAISE(ABORT, 'audit logs cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_audit_logs_prevent_delete "
                "BEFORE DELETE ON audit_logs "
                "BEGIN "
                "SELECT RAISE(ABORT, 'audit logs cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_audit_logs_sensitive_content_check "
                "BEFORE INSERT ON audit_logs "
                "WHEN (lower(COALESCE(NEW.previous_value,'')) LIKE '%password%'"
                " OR lower(COALESCE(NEW.previous_value,'')) LIKE '%password_hash%'"
                " OR lower(COALESCE(NEW.previous_value,'')) LIKE '%password_salt%'"
                " OR lower(COALESCE(NEW.previous_value,'')) LIKE '%token%'"
                " OR lower(COALESCE(NEW.previous_value,'')) LIKE '%secret%'"
                " OR lower(COALESCE(NEW.new_value,'')) LIKE '%password%'"
                " OR lower(COALESCE(NEW.new_value,'')) LIKE '%password_hash%'"
                " OR lower(COALESCE(NEW.new_value,'')) LIKE '%password_salt%'"
                " OR lower(COALESCE(NEW.new_value,'')) LIKE '%token%'"
                " OR lower(COALESCE(NEW.new_value,'')) LIKE '%secret%'"
                " OR lower(COALESCE(NEW.details,'')) LIKE '%password%'"
                " OR lower(COALESCE(NEW.details,'')) LIKE '%password_hash%'"
                " OR lower(COALESCE(NEW.details,'')) LIKE '%password_salt%'"
                " OR lower(COALESCE(NEW.details,'')) LIKE '%token%'"
                " OR lower(COALESCE(NEW.details,'')) LIKE '%secret%') "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'sensitive credentials are not allowed in audit logs'); "
                "END;"),
            QStringLiteral(
                "CREATE TABLE application_settings ("
                "key TEXT PRIMARY KEY,"
                "value TEXT NOT NULL,"
                "value_type TEXT NOT NULL "
                "CHECK (value_type IN ('STRING','INTEGER','BOOLEAN','JSON')),"
                "description TEXT,"
                "updated_by INTEGER,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')), "
                "FOREIGN KEY(updated_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "CHECK (length(trim(key)) > 0)"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_application_settings_updated_by "
                "ON application_settings(updated_by);"),
            QStringLiteral(
                "CREATE INDEX idx_application_settings_updated_at "
                "ON application_settings(updated_at);"),
            QStringLiteral(
                "CREATE TRIGGER trg_application_settings_validate_value "
                "BEFORE INSERT ON application_settings "
                "WHEN (NEW.value_type='INTEGER'"
                " AND NEW.value NOT GLOB '[+-]*'"
                " AND NEW.value NOT GLOB '[0-9]*') "
                "OR (NEW.value_type='INTEGER'"
                " AND NEW.value GLOB '*[^0-9+-]*') "
                "OR (NEW.value_type='BOOLEAN'"
                " AND NEW.value NOT IN ('true','false','1','0')) "
                "OR (NEW.value_type='JSON'"
                " AND json_valid(NEW.value)=0) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'invalid application setting value'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_application_settings_validate_update "
                "BEFORE UPDATE ON application_settings "
                "WHEN NEW.key <> OLD.key "
                "OR (NEW.value_type='INTEGER'"
                " AND NEW.value GLOB '*[^0-9+-]*') "
                "OR (NEW.value_type='BOOLEAN'"
                " AND NEW.value NOT IN ('true','false','1','0')) "
                "OR (NEW.value_type='JSON'"
                " AND json_valid(NEW.value)=0) "
                "OR NEW.value_type NOT IN "
                "('STRING','INTEGER','BOOLEAN','JSON') "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'invalid application setting update'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_application_settings_touch_updated_at "
                "AFTER UPDATE ON application_settings "
                "WHEN NEW.updated_at=OLD.updated_at "
                "BEGIN "
                "UPDATE application_settings "
                "SET updated_at=strftime('%Y-%m-%dT%H:%M:%SZ', 'now') "
                "WHERE key=NEW.key "
                "AND updated_at=OLD.updated_at; "
                "END;")
        }
    };
}

} // namespace smartstock
