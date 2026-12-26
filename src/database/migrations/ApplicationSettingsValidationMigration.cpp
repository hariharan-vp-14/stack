#include "smartstock/database/migrations/ApplicationSettingsValidationMigration.h"

namespace smartstock {

Migration ApplicationSettingsValidationMigration::migration()
{
    const QString integerInsertInvalid =
        QStringLiteral(
            "NEW.value_type='INTEGER' AND "
            "(NEW.value<>trim(NEW.value) "
            "OR NEW.value='' "
            "OR (substr(NEW.value,1,1) IN ('+','-') "
            "AND length(NEW.value)=1) "
            "OR (substr(NEW.value,1,1) IN ('+','-') "
            "AND substr(NEW.value,2) GLOB '*[^0-9]*') "
            "OR (substr(NEW.value,1,1) NOT IN ('+','-') "
            "AND NEW.value GLOB '*[^0-9]*') "
            "OR (substr(NEW.value,1,1) IN ('+','-') "
            "AND CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END "
            "='') "
            "OR (substr(NEW.value,1,1) IN ('+','-') "
            "AND length(CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END)>19) "
            "OR (substr(NEW.value,1,1) NOT IN ('+','-') "
            "AND length(CASE WHEN ltrim(NEW.value,'0')='' "
            "THEN '0' ELSE ltrim(NEW.value,'0') END)>19) "
            "OR (length(CASE "
            "WHEN substr(NEW.value,1,1) IN ('+','-') "
            "THEN CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END "
            "WHEN ltrim(NEW.value,'0')='' THEN '0' "
            "ELSE ltrim(NEW.value,'0') END)=19 "
            "AND substr(NEW.value,1,1)<> '-' "
            "AND CASE "
            "WHEN substr(NEW.value,1,1) IN ('+','-') "
            "THEN CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END "
            "ELSE CASE WHEN ltrim(NEW.value,'0')='' "
            "THEN '0' ELSE ltrim(NEW.value,'0') END END "
            ">'9223372036854775807') "
            "OR (length(CASE "
            "WHEN substr(NEW.value,1,1) IN ('+','-') "
            "THEN CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END "
            "ELSE CASE WHEN ltrim(NEW.value,'0')='' "
            "THEN '0' ELSE ltrim(NEW.value,'0') END END)=19 "
            "AND substr(NEW.value,1,1)= '-' "
            "AND CASE WHEN ltrim(substr(NEW.value,2),'0')='' "
            "THEN '0' ELSE ltrim(substr(NEW.value,2),'0') END "
            ">'9223372036854775808'))");

    const QString integerUpdateInvalid = integerInsertInvalid;

    return {
        12,
        QStringLiteral("harden_application_settings_integer_validation"),
        {
            QStringLiteral(
                "DROP TRIGGER IF EXISTS "
                "trg_application_settings_validate_value;"),
            QStringLiteral(
                "DROP TRIGGER IF EXISTS "
                "trg_application_settings_validate_update;"),
            QString(
                "CREATE TRIGGER trg_application_settings_validate_value "
                "BEFORE INSERT ON application_settings "
                "WHEN (") + integerInsertInvalid +
                QStringLiteral(
                ") OR (NEW.value_type='BOOLEAN' "
                "AND NEW.value NOT IN ('true','false','1','0')) "
                "OR (NEW.value_type='JSON' "
                "AND json_valid(NEW.value)=0) "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'invalid application setting value'); "
                "END;"),
            QString(
                "CREATE TRIGGER trg_application_settings_validate_update "
                "BEFORE UPDATE ON application_settings "
                "WHEN NEW.key <> OLD.key "
                "OR (") + integerUpdateInvalid +
                QStringLiteral(
                ") OR (NEW.value_type='BOOLEAN' "
                "AND NEW.value NOT IN ('true','false','1','0')) "
                "OR (NEW.value_type='JSON' "
                "AND json_valid(NEW.value)=0) "
                "OR NEW.value_type NOT IN "
                "('STRING','INTEGER','BOOLEAN','JSON') "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'invalid application setting update'); "
                "END;")
        }
    };
}

} // namespace smartstock
