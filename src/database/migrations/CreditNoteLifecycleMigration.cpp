#include "smartstock/database/migrations/CreditNoteLifecycleMigration.h"

namespace smartstock {

Migration CreditNoteLifecycleMigration::migration()
{
    return {
        15,
        QStringLiteral("introduce_credit_note_draft_lifecycle"),
        {
            QStringLiteral(
                "CREATE TEMP TABLE credit_note_lifecycle_guard "
                "(valid INTEGER NOT NULL CHECK(valid=0));"),
            QStringLiteral(
                "INSERT INTO credit_note_lifecycle_guard(valid) "
                "SELECT CASE WHEN "
                "EXISTS(SELECT 1 FROM credit_note_items cni "
                "WHERE cni.id<=0 OR cni.invoice_item_id IS NULL "
                "OR NOT EXISTS(SELECT 1 FROM credit_notes cn "
                "WHERE cn.id=cni.credit_note_id) "
                "OR NOT EXISTS(SELECT 1 FROM invoice_items ii "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE ii.id=cni.invoice_item_id "
                "AND ii.invoice_id=cn.invoice_id)) "
                "OR EXISTS(SELECT 1 FROM credit_notes cn "
                "WHERE cn.status='ISSUED' "
                "AND NOT EXISTS(SELECT 1 FROM credit_note_items cni "
                "WHERE cni.credit_note_id=cn.id)) "
                "OR EXISTS(SELECT cni.invoice_item_id "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cn.status='ISSUED' "
                "GROUP BY cni.invoice_item_id "
                "HAVING SUM(cni.quantity)>"
                "(SELECT ii.quantity FROM invoice_items ii "
                "WHERE ii.id=cni.invoice_item_id)) "
                "OR EXISTS(SELECT 1 FROM credit_note_items "
                "GROUP BY credit_note_id,invoice_item_id "
                "HAVING COUNT(*)>1) "
                "THEN 1 ELSE 0 END;"),
            QStringLiteral(
                "CREATE TEMP TABLE credit_notes_m15 AS "
                "SELECT id,credit_note_number,invoice_id,customer_id,"
                "sale_return_id,refund_id,issue_date,status,subtotal_minor,"
                "tax_minor,discount_minor,amount_minor,reason,notes,created_by,"
                "created_at,updated_at FROM credit_notes;"),
            QStringLiteral(
                "CREATE TEMP TABLE credit_note_items_m15 AS "
                "SELECT id,credit_note_id,invoice_item_id,product_id,"
                "product_description,quantity,unit_selling_price_minor,"
                "tax_rate_basis_points,discount_minor,line_total_minor,created_at "
                "FROM credit_note_items;"),
            QStringLiteral("DROP TABLE credit_note_items;"),
            QStringLiteral("DROP TABLE credit_notes;"),
            QStringLiteral(
                "CREATE TABLE credit_notes ("
                "id INTEGER PRIMARY KEY,"
                "credit_note_number TEXT NOT NULL UNIQUE,"
                "invoice_id INTEGER NOT NULL,"
                "customer_id INTEGER,"
                "sale_return_id INTEGER,"
                "refund_id INTEGER,"
                "issue_date TEXT NOT NULL,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT','ISSUED','VOIDED')),"
                "subtotal_minor INTEGER NOT NULL CHECK (subtotal_minor >= 0),"
                "tax_minor INTEGER NOT NULL DEFAULT 0 CHECK (tax_minor >= 0),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (discount_minor >= 0),"
                "amount_minor INTEGER NOT NULL "
                "CHECK (amount_minor >= 0 "
                "AND discount_minor <= subtotal_minor "
                "AND amount_minor = subtotal_minor - discount_minor + tax_minor),"
                "reason TEXT NOT NULL,"
                "notes TEXT,"
                "created_by INTEGER NOT NULL,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(invoice_id) REFERENCES invoices(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(customer_id) REFERENCES customers(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(sale_return_id) REFERENCES sales_returns(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(refund_id) REFERENCES refunds(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT);"),
            QStringLiteral(
                "INSERT INTO credit_notes("
                "id,credit_note_number,invoice_id,customer_id,sale_return_id,"
                "refund_id,issue_date,status,subtotal_minor,tax_minor,"
                "discount_minor,amount_minor,reason,notes,created_by,created_at,"
                "updated_at) "
                "SELECT id,credit_note_number,invoice_id,customer_id,"
                "sale_return_id,refund_id,issue_date,status,subtotal_minor,"
                "tax_minor,discount_minor,amount_minor,reason,notes,created_by,"
                "created_at,updated_at FROM credit_notes_m15;"),
            QStringLiteral(
                "CREATE TABLE credit_note_items ("
                "id INTEGER PRIMARY KEY CHECK(id>0),"
                "credit_note_id INTEGER NOT NULL,"
                "invoice_item_id INTEGER NOT NULL,"
                "product_id INTEGER,"
                "product_description TEXT NOT NULL,"
                "quantity INTEGER NOT NULL CHECK (quantity > 0),"
                "unit_selling_price_minor INTEGER NOT NULL "
                "CHECK (unit_selling_price_minor >= 0),"
                "tax_rate_basis_points INTEGER NOT NULL DEFAULT 0 "
                "CHECK (tax_rate_basis_points >= 0 "
                "AND tax_rate_basis_points <= 10000),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (discount_minor >= 0),"
                "line_total_minor INTEGER NOT NULL "
                "CHECK (line_total_minor >= 0 "
                "AND discount_minor <= quantity * unit_selling_price_minor),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(credit_note_id) REFERENCES credit_notes(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(invoice_item_id) REFERENCES invoice_items(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id) "
                "ON UPDATE RESTRICT ON DELETE RESTRICT);"),
            QStringLiteral(
                "INSERT INTO credit_note_items("
                "id,credit_note_id,invoice_item_id,product_id,"
                "product_description,quantity,unit_selling_price_minor,"
                "tax_rate_basis_points,discount_minor,line_total_minor,created_at) "
                "SELECT id,credit_note_id,invoice_item_id,product_id,"
                "product_description,quantity,unit_selling_price_minor,"
                "tax_rate_basis_points,discount_minor,line_total_minor,created_at "
                "FROM credit_note_items_m15;"),
            QStringLiteral("DROP TABLE credit_notes_m15;"),
            QStringLiteral("DROP TABLE credit_note_items_m15;"),
            QStringLiteral("DROP TABLE credit_note_lifecycle_guard;"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_invoice_id "
                "ON credit_notes(invoice_id);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_status ON credit_notes(status);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_issue_date "
                "ON credit_notes(issue_date);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_customer_id "
                "ON credit_notes(customer_id);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_sale_return_id "
                "ON credit_notes(sale_return_id);"),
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
                "CREATE TRIGGER trg_credit_notes_require_draft_insert "
                "BEFORE INSERT ON credit_notes "
                "WHEN NEW.status<>'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT,'new credit notes must be DRAFT'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_customer_consistency "
                "BEFORE INSERT ON credit_notes "
                "WHEN NEW.customer_id IS NOT NULL "
                "AND NEW.customer_id<>(SELECT customer_id FROM invoices "
                "WHERE id=NEW.invoice_id) "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit note customer does not match the invoice'); "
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
                "HAVING SUM(cni.quantity)+COALESCE(("
                "SELECT SUM(active.quantity) "
                "FROM credit_note_items active "
                "JOIN credit_notes active_note "
                "ON active_note.id=active.credit_note_id "
                "WHERE active.invoice_item_id=cni.invoice_item_id "
                "AND active_note.status='ISSUED'),0)>ii.quantity) "
                "AND COALESCE((SELECT SUM(amount_minor) FROM credit_notes "
                "WHERE invoice_id=OLD.invoice_id AND status='ISSUED'),0)"
                "+NEW.amount_minor<=(SELECT total_minor FROM invoices "
                "WHERE id=OLD.invoice_id)) "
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
                "CREATE TRIGGER trg_credit_notes_prevent_delete "
                "BEFORE DELETE ON credit_notes "
                "BEGIN "
                "SELECT RAISE(ABORT,'credit notes cannot be deleted'); "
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
                "WHEN COALESCE((SELECT SUM(cni.quantity) "
                "FROM credit_note_items cni "
                "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                "WHERE cni.invoice_item_id=NEW.invoice_item_id "
                "AND (cn.status='ISSUED' OR cn.id=NEW.credit_note_id)),0)"
                "+NEW.quantity>(SELECT quantity FROM invoice_items "
                "WHERE id=NEW.invoice_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT,'invalid or excess draft credit item'); "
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
                "WHEN 1 "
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
