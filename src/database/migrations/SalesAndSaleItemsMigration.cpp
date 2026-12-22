#include "smartstock/database/migrations/SalesAndSaleItemsMigration.h"

namespace smartstock {

Migration SalesAndSaleItemsMigration::migration()
{
    return {
        5,
        QStringLiteral("create_sales_and_sale_items"),
        {
            QStringLiteral(
                "CREATE TABLE sales ("
                "id INTEGER PRIMARY KEY,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "customer_id INTEGER,"
                "created_by INTEGER NOT NULL,"
                "sale_date TEXT NOT NULL,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT', 'COMPLETED', 'CANCELLED')),"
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
                "FOREIGN KEY(customer_id) REFERENCES customers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_sales_customer_id ON sales(customer_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_status ON sales(status);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_sale_date ON sales(sale_date);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_created_by ON sales(created_by);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_reference_number "
                "ON sales(reference_number);"),
            QStringLiteral(
                "CREATE TABLE sale_items ("
                "id INTEGER PRIMARY KEY,"
                "sale_id INTEGER NOT NULL,"
                "product_id INTEGER NOT NULL,"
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
                "FOREIGN KEY(sale_id) REFERENCES sales(id)"
                " ON UPDATE RESTRICT ON DELETE CASCADE,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_sale_items_sale_id "
                "ON sale_items(sale_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sale_items_product_id "
                "ON sale_items(product_id);"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_prevent_completed_delete "
                "BEFORE DELETE ON sales "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed sale records cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_prevent_completed_update "
                "BEFORE UPDATE ON sales "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed sale records cannot be updated'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sale_items_prevent_completed_insert "
                "BEFORE INSERT ON sale_items "
                "WHEN (SELECT status FROM sales "
                "WHERE id = NEW.sale_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'items cannot be added to a non-draft sale'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sale_items_prevent_completed_update "
                "BEFORE UPDATE ON sale_items "
                "WHEN (SELECT status FROM sales "
                "WHERE id = OLD.sale_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed sale items cannot be updated'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sale_items_prevent_completed_delete "
                "BEFORE DELETE ON sale_items "
                "WHEN (SELECT status FROM sales "
                "WHERE id = OLD.sale_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed sale items cannot be deleted'); "
                "END;")
        }
    };
}

} // namespace smartstock
