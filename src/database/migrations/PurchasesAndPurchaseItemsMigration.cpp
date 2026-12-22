#include "smartstock/database/migrations/PurchasesAndPurchaseItemsMigration.h"

namespace smartstock {

Migration PurchasesAndPurchaseItemsMigration::migration()
{
    return {
        4,
        QStringLiteral("create_purchases_and_purchase_items"),
        {
            QStringLiteral(
                "CREATE TABLE purchases ("
                "id INTEGER PRIMARY KEY,"
                "supplier_id INTEGER NOT NULL,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "created_by INTEGER NOT NULL,"
                "purchase_date TEXT NOT NULL,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT', 'ORDERED', 'RECEIVED', 'CANCELLED')),"
                "subtotal_minor INTEGER NOT NULL "
                "CHECK (subtotal_minor >= 0),"
                "tax_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (tax_minor >= 0),"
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
                "FOREIGN KEY(supplier_id) REFERENCES suppliers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_purchases_supplier_id "
                "ON purchases(supplier_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchases_status "
                "ON purchases(status);"),
            QStringLiteral(
                "CREATE INDEX idx_purchases_purchase_date "
                "ON purchases(purchase_date);"),
            QStringLiteral(
                "CREATE INDEX idx_purchases_created_by "
                "ON purchases(created_by);"),
            QStringLiteral(
                "CREATE TABLE purchase_items ("
                "id INTEGER PRIMARY KEY,"
                "purchase_id INTEGER NOT NULL,"
                "product_id INTEGER NOT NULL,"
                "quantity INTEGER NOT NULL CHECK (quantity > 0),"
                "unit_purchase_price_minor INTEGER NOT NULL "
                "CHECK (unit_purchase_price_minor >= 0),"
                "tax_rate_basis_points INTEGER NOT NULL DEFAULT 0 "
                "CHECK (tax_rate_basis_points >= 0 "
                "AND tax_rate_basis_points <= 10000),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (discount_minor >= 0),"
                "line_total_minor INTEGER NOT NULL "
                "CHECK (line_total_minor >= 0 "
                "AND discount_minor <= quantity * unit_purchase_price_minor),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(purchase_id) REFERENCES purchases(id)"
                " ON UPDATE RESTRICT ON DELETE CASCADE,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_items_purchase_id "
                "ON purchase_items(purchase_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_items_product_id "
                "ON purchase_items(product_id);"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchases_prevent_completed_delete "
                "BEFORE DELETE ON purchases "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed purchase records cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchases_prevent_completed_update "
                "BEFORE UPDATE ON purchases "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed purchase records cannot be updated'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_items_prevent_completed_insert "
                "BEFORE INSERT ON purchase_items "
                "WHEN (SELECT status FROM purchases "
                "WHERE id = NEW.purchase_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'items cannot be added to a non-draft purchase'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_items_prevent_completed_update "
                "BEFORE UPDATE ON purchase_items "
                "WHEN (SELECT status FROM purchases "
                "WHERE id = OLD.purchase_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed purchase items cannot be updated'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_items_prevent_completed_delete "
                "BEFORE DELETE ON purchase_items "
                "WHEN (SELECT status FROM purchases "
                "WHERE id = OLD.purchase_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed purchase items cannot be deleted'); "
                "END;")
        }
    };
}

} // namespace smartstock
