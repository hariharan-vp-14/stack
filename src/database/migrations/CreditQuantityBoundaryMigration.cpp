#include "smartstock/database/migrations/CreditQuantityBoundaryMigration.h"

namespace smartstock {

Migration CreditQuantityBoundaryMigration::migration()
{
    return {
        14,
        QStringLiteral("harden_credit_quantity_relationships"),
        {
            QStringLiteral(
                "CREATE TEMP TABLE credit_quantity_historical_guard "
                "(valid INTEGER NOT NULL CHECK(valid=0));"),
            QStringLiteral(
                "INSERT INTO credit_quantity_historical_guard(valid) "
                "SELECT CASE WHEN "
                "EXISTS(SELECT 1 FROM credit_note_items "
                "WHERE invoice_item_id IS NULL) "
                "OR EXISTS("
                "SELECT 1 FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "JOIN invoice_items ii ON ii.id=cni.invoice_item_id "
                "WHERE ii.invoice_id<>cn.invoice_id) "
                "OR EXISTS("
                "SELECT cni.invoice_item_id "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cn.status='ISSUED' "
                "GROUP BY cni.invoice_item_id "
                "HAVING COALESCE(SUM(cni.quantity),0)> "
                "(SELECT ii.quantity FROM invoice_items ii "
                "WHERE ii.id=cni.invoice_item_id)) "
                "OR EXISTS("
                "SELECT 1 FROM credit_notes cn "
                "WHERE cn.status='ISSUED' "
                "AND NOT EXISTS("
                "SELECT 1 FROM credit_note_items cni "
                "WHERE cni.credit_note_id=cn.id)) "
                "THEN 1 ELSE 0 END;"),
            QStringLiteral(
                "DROP TRIGGER IF EXISTS "
                "trg_credit_note_items_quantity_limit;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_quantity_limit "
                "BEFORE INSERT ON credit_note_items "
                "WHEN NEW.invoice_item_id IS NULL "
                "OR NOT EXISTS("
                "SELECT 1 FROM invoice_items ii "
                "JOIN credit_notes cn ON cn.id=NEW.credit_note_id "
                "WHERE ii.id=NEW.invoice_item_id "
                "AND ii.invoice_id=cn.invoice_id) "
                "OR ("
                "COALESCE("
                "(SELECT SUM(cni.quantity) "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cni.invoice_item_id=NEW.invoice_item_id "
                "AND cn.status='ISSUED'),0) "
                "+ NEW.quantity "
                "> (SELECT ii.quantity FROM invoice_items ii "
                "WHERE ii.id=NEW.invoice_item_id)) "
                "BEGIN "
                "SELECT RAISE(ABORT, "
                "'invalid or excess credit quantity for invoice item'); "
                "END;")
        }
    };
}

} // namespace smartstock
