#include "smartstock/database/migrations/CreditNoteIntegrityMigration.h"

namespace smartstock {

Migration CreditNoteIntegrityMigration::migration()
{
    return {
        16,
        QStringLiteral("harden_credit_note_quantity_and_lifecycle"),
        {
            QStringLiteral(
                "CREATE TEMP TABLE credit_note_integrity_guard "
                "(valid INTEGER NOT NULL CHECK(valid=0));"),
            QStringLiteral(
                "INSERT INTO credit_note_integrity_guard(valid) "
                "SELECT CASE WHEN "
                "EXISTS(SELECT 1 FROM invoice_items "
                "WHERE typeof(quantity)<>'integer' OR quantity<1 "
                "OR quantity>2147483647 "
                "OR unit_selling_price_minor<0 "
                "OR unit_selling_price_minor>9223372036854775807/quantity) "
                "OR EXISTS(SELECT 1 FROM credit_note_items "
                "WHERE typeof(quantity)<>'integer' OR quantity<1 "
                "OR quantity>2147483647 "
                "OR unit_selling_price_minor<0 "
                "OR unit_selling_price_minor>9223372036854775807/quantity) "
                "OR EXISTS(SELECT 1 FROM credit_notes cn "
                "JOIN invoices i ON i.id=cn.invoice_id "
                "WHERE cn.status='ISSUED' "
                "AND i.status IN ('DRAFT','VOIDED','CANCELLED')) "
                "OR EXISTS(SELECT cn.invoice_id FROM credit_notes cn "
                "JOIN invoices i ON i.id=cn.invoice_id "
                "WHERE cn.status='ISSUED' "
                "GROUP BY cn.invoice_id,i.total_minor "
                "HAVING SUM(cn.amount_minor)>i.total_minor) "
                "OR EXISTS(SELECT cni.invoice_item_id "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "JOIN invoice_items ii ON ii.id=cni.invoice_item_id "
                "WHERE cn.status='ISSUED' "
                "GROUP BY cni.invoice_item_id,ii.quantity "
                "HAVING SUM(cni.quantity)>ii.quantity) "
                "OR EXISTS(SELECT 1 FROM credit_notes cn "
                "WHERE cn.status='ISSUED' AND NOT EXISTS("
                "SELECT 1 FROM credit_note_items cni "
                "WHERE cni.credit_note_id=cn.id)) "
                "OR EXISTS(SELECT 1 FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "JOIN invoice_items ii ON ii.id=cni.invoice_item_id "
                "WHERE cn.status='ISSUED' AND ii.invoice_id<>cn.invoice_id) "
                "THEN 1 ELSE 0 END;"),
            QStringLiteral(
                "CREATE TABLE credit_note_items_m16 ("
                "id INTEGER PRIMARY KEY CHECK(id>0),"
                "credit_note_id INTEGER NOT NULL,"
                "invoice_item_id INTEGER NOT NULL,"
                "product_id INTEGER,"
                "product_description TEXT NOT NULL,"
                "quantity ANY NOT NULL "
                "CHECK(typeof(quantity)='integer' "
                "AND quantity BETWEEN 1 AND 2147483647),"
                "unit_selling_price_minor INTEGER NOT NULL "
                "CHECK(unit_selling_price_minor>=0 "
                "AND unit_selling_price_minor<=9223372036854775807/quantity),"
                "tax_rate_basis_points INTEGER NOT NULL DEFAULT 0 "
                "CHECK(tax_rate_basis_points BETWEEN 0 AND 10000),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK(discount_minor>=0 "
                "AND discount_minor<=quantity*unit_selling_price_minor),"
                "line_total_minor INTEGER NOT NULL "
                "CHECK(line_total_minor>=0),"
                "created_at TEXT NOT NULL "
                "DEFAULT(strftime('%Y-%m-%dT%H:%M:%SZ','now')),"
                "FOREIGN KEY(credit_note_id) REFERENCES credit_notes(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(invoice_item_id) REFERENCES invoice_items(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT"
                ") STRICT;"),
            QStringLiteral(
                "INSERT INTO credit_note_items_m16("
                "id,credit_note_id,invoice_item_id,product_id,"
                "product_description,quantity,unit_selling_price_minor,"
                "tax_rate_basis_points,discount_minor,line_total_minor,created_at) "
                "SELECT id,credit_note_id,invoice_item_id,product_id,"
                "product_description,quantity,unit_selling_price_minor,"
                "tax_rate_basis_points,discount_minor,line_total_minor,created_at "
                "FROM credit_note_items;"),
            QStringLiteral(
                "DROP TRIGGER trg_credit_notes_validate_transition;"),
            QStringLiteral("DROP TABLE credit_note_items;"),
            QStringLiteral(
                "ALTER TABLE credit_note_items_m16 "
                "RENAME TO credit_note_items;"),
            QStringLiteral("DROP TABLE credit_note_integrity_guard;"),
            QStringLiteral(
                "CREATE INDEX idx_credit_note_items_credit_note_id "
                "ON credit_note_items(credit_note_id);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_note_items_invoice_item_id "
                "ON credit_note_items(invoice_item_id);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_note_items_product_id "
                "ON credit_note_items(product_id);"),
            QStringLiteral(
                "CREATE UNIQUE INDEX idx_credit_note_items_credit_invoice_unique "
                "ON credit_note_items(credit_note_id,invoice_item_id);"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoice_items_quantity_supported_insert "
                "BEFORE INSERT ON invoice_items "
                "WHEN typeof(NEW.quantity)<>'integer' "
                "OR NEW.quantity NOT BETWEEN 1 AND 2147483647 "
                "OR NEW.unit_selling_price_minor<0 "
                "OR NEW.unit_selling_price_minor>"
                "9223372036854775807/NEW.quantity "
                "BEGIN SELECT RAISE(ABORT,'invalid invoice item quantity or value'); END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoice_items_quantity_supported_update "
                "BEFORE UPDATE ON invoice_items "
                "WHEN typeof(NEW.quantity)<>'integer' "
                "OR NEW.quantity NOT BETWEEN 1 AND 2147483647 "
                "OR NEW.unit_selling_price_minor<0 "
                "OR NEW.unit_selling_price_minor>"
                "9223372036854775807/NEW.quantity "
                "BEGIN SELECT RAISE(ABORT,'invalid invoice item quantity or value'); END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_prevent_replace "
                "BEFORE INSERT ON credit_notes "
                "WHEN EXISTS(SELECT 1 FROM credit_notes existing "
                "WHERE existing.id=NEW.id "
                "OR existing.credit_note_number=NEW.credit_note_number) "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note headers cannot be replaced'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_require_eligible_invoice "
                "BEFORE UPDATE OF status ON credit_notes "
                "WHEN OLD.status='DRAFT' AND NEW.status='ISSUED' "
                "AND NOT EXISTS(SELECT 1 FROM invoices i "
                "WHERE i.id=NEW.invoice_id "
                "AND i.status NOT IN ('DRAFT','VOIDED','CANCELLED')) "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note requires an eligible invoice'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoices_preserve_issued_credit_eligibility "
                "BEFORE UPDATE OF status ON invoices "
                "WHEN NEW.status IN ('DRAFT','VOIDED','CANCELLED') "
                "AND EXISTS(SELECT 1 FROM credit_notes cn "
                "WHERE cn.invoice_id=OLD.id AND cn.status='ISSUED') "
                "BEGIN "
                "SELECT RAISE(ABORT,'void issued credit notes before changing invoice status'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_validate_transition "
                "BEFORE UPDATE ON credit_notes "
                "WHEN NOT ("
                "(OLD.status='DRAFT' AND NEW.status='ISSUED' "
                "AND NEW.credit_note_number IS OLD.credit_note_number "
                "AND NEW.invoice_id IS OLD.invoice_id "
                "AND NEW.customer_id IS OLD.customer_id "
                "AND NEW.sale_return_id IS OLD.sale_return_id "
                "AND NEW.refund_id IS OLD.refund_id "
                "AND NEW.issue_date IS OLD.issue_date "
                "AND NEW.subtotal_minor IS OLD.subtotal_minor "
                "AND NEW.tax_minor IS OLD.tax_minor "
                "AND NEW.discount_minor IS OLD.discount_minor "
                "AND NEW.amount_minor IS OLD.amount_minor "
                "AND NEW.reason IS OLD.reason "
                "AND NEW.notes IS OLD.notes "
                "AND NEW.created_by IS OLD.created_by "
                "AND NEW.created_at IS OLD.created_at "
                "AND NEW.updated_at IS OLD.updated_at "
                "AND EXISTS(SELECT 1 FROM credit_note_items cni "
                "WHERE cni.credit_note_id=OLD.id) "
                "AND NOT EXISTS(SELECT 1 FROM credit_note_items cni "
                "JOIN invoice_items ii ON ii.id=cni.invoice_item_id "
                "WHERE cni.credit_note_id=OLD.id "
                "AND ii.invoice_id<>OLD.invoice_id) "
                "AND NOT EXISTS(SELECT cni.invoice_item_id "
                "FROM credit_note_items cni "
                "JOIN invoice_items ii ON ii.id=cni.invoice_item_id "
                "WHERE cni.credit_note_id=OLD.id "
                "GROUP BY cni.invoice_item_id,ii.quantity "
                "HAVING SUM(cni.quantity)>ii.quantity-COALESCE(("
                "SELECT SUM(active.quantity) "
                "FROM credit_note_items active "
                "JOIN credit_notes active_note "
                "ON active_note.id=active.credit_note_id "
                "WHERE active.invoice_item_id=cni.invoice_item_id "
                "AND active_note.status='ISSUED'),0)) "
                "AND NEW.amount_minor<=(SELECT total_minor FROM invoices "
                "WHERE id=OLD.invoice_id) "
                "AND COALESCE((SELECT SUM(amount_minor) FROM credit_notes "
                "WHERE invoice_id=OLD.invoice_id AND status='ISSUED'),0)"
                "<=(SELECT total_minor FROM invoices "
                "WHERE id=OLD.invoice_id)-NEW.amount_minor) "
                "OR (OLD.status='ISSUED' AND NEW.status='VOIDED' "
                "AND NEW.credit_note_number IS OLD.credit_note_number "
                "AND NEW.invoice_id IS OLD.invoice_id "
                "AND NEW.customer_id IS OLD.customer_id "
                "AND NEW.sale_return_id IS OLD.sale_return_id "
                "AND NEW.refund_id IS OLD.refund_id "
                "AND NEW.issue_date IS OLD.issue_date "
                "AND NEW.subtotal_minor IS OLD.subtotal_minor "
                "AND NEW.tax_minor IS OLD.tax_minor "
                "AND NEW.discount_minor IS OLD.discount_minor "
                "AND NEW.amount_minor IS OLD.amount_minor "
                "AND NEW.reason IS OLD.reason "
                "AND NEW.notes IS OLD.notes "
                "AND NEW.created_by IS OLD.created_by "
                "AND NEW.created_at IS OLD.created_at "
                "AND NEW.updated_at IS OLD.updated_at)) "
                "BEGIN "
                "SELECT RAISE(ABORT,'invalid credit note status transition'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_require_draft "
                "BEFORE INSERT ON credit_note_items "
                "WHEN NOT EXISTS(SELECT 1 FROM credit_notes cn "
                "JOIN invoice_items ii ON ii.id=NEW.invoice_item_id "
                "WHERE cn.id=NEW.credit_note_id AND cn.status='DRAFT' "
                "AND ii.invoice_id=cn.invoice_id) "
                "BEGIN "
                "SELECT RAISE(ABORT,'invalid draft credit item relationship'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_quantity_limit "
                "BEFORE INSERT ON credit_note_items "
                "WHEN typeof(NEW.quantity)<>'integer' "
                "OR NEW.quantity NOT BETWEEN 1 AND 2147483647 "
                "OR COALESCE((SELECT SUM(cni.quantity) "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cni.invoice_item_id=NEW.invoice_item_id "
                "AND (cn.status='ISSUED' OR cn.id=NEW.credit_note_id)),0)"
                "+NEW.quantity>(SELECT quantity FROM invoice_items "
                "WHERE id=NEW.invoice_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT,'invalid or excess credit note quantity'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_prevent_replace "
                "BEFORE INSERT ON credit_note_items "
                "WHEN (NEW.id>0 AND EXISTS(SELECT 1 FROM credit_note_items "
                "WHERE id=NEW.id)) "
                "OR EXISTS(SELECT 1 FROM credit_note_items "
                "WHERE credit_note_id=NEW.credit_note_id "
                "AND invoice_item_id=NEW.invoice_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note item already exists'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_prevent_update "
                "BEFORE UPDATE ON credit_note_items "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note items cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_prevent_delete "
                "BEFORE DELETE ON credit_note_items "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note items cannot be deleted'); "
                "END;")
        }
    };
}

} // namespace smartstock
