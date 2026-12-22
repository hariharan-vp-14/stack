#include "smartstock/database/migrations/InvoicesAndCreditNotesMigration.h"

namespace smartstock {

Migration InvoicesAndCreditNotesMigration::migration()
{
    return {
        8,
        QStringLiteral("create_invoices_and_credit_notes"),
        {
            QStringLiteral(
                "CREATE TABLE invoices ("
                "id INTEGER PRIMARY KEY,"
                "invoice_number TEXT NOT NULL UNIQUE,"
                "sale_id INTEGER NOT NULL UNIQUE,"
                "customer_id INTEGER,"
                "issue_date TEXT NOT NULL,"
                "due_date TEXT,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT','ISSUED','PAID','PARTIALLY_PAID','OVERDUE','VOIDED','CANCELLED')),"
                "subtotal_minor INTEGER NOT NULL CHECK (subtotal_minor >= 0),"
                "tax_minor INTEGER NOT NULL DEFAULT 0 CHECK (tax_minor >= 0),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (discount_minor >= 0),"
                "total_minor INTEGER NOT NULL "
                "CHECK (total_minor >= 0 "
                "AND discount_minor <= subtotal_minor "
                "AND total_minor = subtotal_minor - discount_minor + tax_minor),"
                "notes TEXT,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(sale_id) REFERENCES sales(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(customer_id) REFERENCES customers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_invoices_status ON invoices(status);"),
            QStringLiteral(
                "CREATE INDEX idx_invoices_issue_date ON invoices(issue_date);"),
            QStringLiteral(
                "CREATE INDEX idx_invoices_due_date ON invoices(due_date);"),
            QStringLiteral(
                "CREATE INDEX idx_invoices_sale_id ON invoices(sale_id);"),
            QStringLiteral(
                "CREATE INDEX idx_invoices_customer_id ON invoices(customer_id);"),
            QStringLiteral(
                "CREATE TABLE invoice_items ("
                "id INTEGER PRIMARY KEY,"
                "invoice_id INTEGER NOT NULL,"
                "sale_item_id INTEGER,"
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
                "FOREIGN KEY(invoice_id) REFERENCES invoices(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(sale_item_id) REFERENCES sale_items(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_invoice_items_invoice_id "
                "ON invoice_items(invoice_id);"),
            QStringLiteral(
                "CREATE INDEX idx_invoice_items_product_id "
                "ON invoice_items(product_id);"),
            QStringLiteral(
                "CREATE TABLE invoice_sequences ("
                "sequence_key TEXT PRIMARY KEY,"
                "prefix TEXT NOT NULL,"
                "next_number INTEGER NOT NULL CHECK (next_number > 0),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
                ");"),
            QStringLiteral(
                "INSERT OR IGNORE INTO invoice_sequences"
                "(sequence_key,prefix,next_number)"
                " VALUES('INVOICE','INV',1);"),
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
                "CHECK (status IN ('ISSUED','VOIDED')),"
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
                "FOREIGN KEY(invoice_id) REFERENCES invoices(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(customer_id) REFERENCES customers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(sale_return_id) REFERENCES sales_returns(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(refund_id) REFERENCES refunds(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_invoice_id "
                "ON credit_notes(invoice_id);"),
            QStringLiteral(
                "CREATE INDEX idx_credit_notes_status "
                "ON credit_notes(status);"),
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
                "CREATE TABLE credit_note_items ("
                "id INTEGER PRIMARY KEY,"
                "credit_note_id INTEGER NOT NULL,"
                "invoice_item_id INTEGER,"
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
                "FOREIGN KEY(credit_note_id) REFERENCES credit_notes(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(invoice_item_id) REFERENCES invoice_items(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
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
                "CREATE TRIGGER trg_invoices_require_completed_sale "
                "BEFORE INSERT ON invoices "
                "WHEN (SELECT status FROM sales WHERE id=NEW.sale_id) <> 'COMPLETED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'invoice requires a completed sale'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoices_match_sale_totals "
                "BEFORE INSERT ON invoices "
                "WHEN NEW.subtotal_minor <> "
                "(SELECT subtotal_minor FROM sales WHERE id=NEW.sale_id) "
                "OR NEW.discount_minor <> "
                "(SELECT discount_minor FROM sales WHERE id=NEW.sale_id) "
                "OR NEW.tax_minor <> "
                "(SELECT tax_minor FROM sales WHERE id=NEW.sale_id) "
                "OR NEW.total_minor <> "
                "(SELECT total_minor FROM sales WHERE id=NEW.sale_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'invoice totals must match the sale totals'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoices_customer_consistency "
                "BEFORE INSERT ON invoices "
                "WHEN NEW.customer_id IS NOT NULL "
                "AND NEW.customer_id <> "
                "(SELECT customer_id FROM sales WHERE id=NEW.sale_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'invoice customer does not match the sale'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoices_prevent_finalized_update "
                "BEFORE UPDATE ON invoices "
                "WHEN OLD.status <> 'DRAFT' "
                "AND (OLD.invoice_number<>NEW.invoice_number "
                "OR OLD.sale_id<>NEW.sale_id "
                "OR OLD.customer_id IS NOT NEW.customer_id "
                "OR OLD.subtotal_minor<>NEW.subtotal_minor "
                "OR OLD.tax_minor<>NEW.tax_minor "
                "OR OLD.discount_minor<>NEW.discount_minor "
                "OR OLD.total_minor<>NEW.total_minor "
                "OR NOT (OLD.status='ISSUED' "
                "AND NEW.status IN ('PAID','PARTIALLY_PAID','OVERDUE','VOIDED','CANCELLED'))) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized invoice records cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoices_prevent_delete "
                "BEFORE DELETE ON invoices "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized invoices cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoice_items_require_draft_invoice "
                "BEFORE INSERT ON invoice_items "
                "WHEN (SELECT status FROM invoices WHERE id=NEW.invoice_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'invoice items require a draft invoice'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoice_items_prevent_update "
                "BEFORE UPDATE ON invoice_items "
                "WHEN (SELECT status FROM invoices WHERE id=OLD.invoice_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized invoice items cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_invoice_items_prevent_delete "
                "BEFORE DELETE ON invoice_items "
                "WHEN (SELECT status FROM invoices WHERE id=OLD.invoice_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized invoice items cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_invoice_limit "
                "BEFORE INSERT ON credit_notes "
                "WHEN NEW.status='ISSUED' "
                "AND COALESCE((SELECT SUM(amount_minor) "
                "FROM credit_notes "
                "WHERE invoice_id=NEW.invoice_id "
                "AND status='ISSUED'),0) + NEW.amount_minor "
                "> (SELECT total_minor FROM invoices WHERE id=NEW.invoice_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit note exceeds the invoice eligible balance'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_customer_consistency "
                "BEFORE INSERT ON credit_notes "
                "WHEN NEW.customer_id IS NOT NULL "
                "AND NEW.customer_id <> "
                "(SELECT customer_id FROM invoices WHERE id=NEW.invoice_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit note customer does not match the invoice'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_allow_issue_or_void "
                "BEFORE UPDATE ON credit_notes "
                "WHEN NOT (OLD.status='ISSUED' "
                "AND NEW.status='VOIDED' "
                "AND NEW.amount_minor=OLD.amount_minor "
                "AND NEW.invoice_id=OLD.invoice_id "
                "AND NEW.credit_note_number=OLD.credit_note_number) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'issued credit notes cannot be modified except to VOIDED'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_notes_prevent_delete "
                "BEFORE DELETE ON credit_notes "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit notes cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_require_issued_note "
                "BEFORE INSERT ON credit_note_items "
                "WHEN (SELECT status FROM credit_notes "
                "WHERE id=NEW.credit_note_id) <> 'ISSUED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit note items require an issued credit note'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_prevent_update "
                "BEFORE UPDATE ON credit_note_items "
                "WHEN 1 "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit note items cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_credit_note_items_prevent_delete "
                "BEFORE DELETE ON credit_note_items "
                "BEGIN "
                "SELECT RAISE(ABORT, 'credit note items cannot be deleted'); "
                "END;")
        }
    };
}

} // namespace smartstock
