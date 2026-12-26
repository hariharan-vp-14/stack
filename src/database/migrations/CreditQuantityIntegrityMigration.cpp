#include "smartstock/database/migrations/CreditQuantityIntegrityMigration.h"

namespace smartstock {

Migration CreditQuantityIntegrityMigration::migration()
{
    return {
        13,
        QStringLiteral("harden_credit_note_quantity_integrity"),
        {
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_quantity_limit "
                "BEFORE INSERT ON credit_note_items "
                "WHEN NEW.invoice_item_id IS NOT NULL "
                "AND COALESCE("
                "(SELECT SUM(cni.quantity) "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cni.invoice_item_id=NEW.invoice_item_id "
                "AND cn.status='ISSUED'),0) "
                "+ NEW.quantity "
                "> (SELECT quantity FROM invoice_items "
                "WHERE id=NEW.invoice_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'credit quantity exceeds the original invoice item quantity'); "
                "END;")
        }
    };
}

} // namespace smartstock
