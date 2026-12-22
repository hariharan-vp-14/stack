#include "smartstock/database/migrations/SalesAndPurchaseReturnsMigration.h"

namespace smartstock {

Migration SalesAndPurchaseReturnsMigration::migration()
{
    return {
        7,
        QStringLiteral("create_sales_and_purchase_returns"),
        {
            QStringLiteral(
                "CREATE TABLE sales_returns ("
                "id INTEGER PRIMARY KEY,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "sale_id INTEGER NOT NULL,"
                "customer_id INTEGER,"
                "created_by INTEGER NOT NULL,"
                "return_date TEXT NOT NULL,"
                "expires_at TEXT,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT','PENDING_ACCEPTANCE','COMPLETED','CANCELLED','EXPIRED')),"
                "subtotal_minor INTEGER NOT NULL CHECK (subtotal_minor >= 0),"
                "tax_minor INTEGER NOT NULL DEFAULT 0 CHECK (tax_minor >= 0),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 CHECK (discount_minor >= 0),"
                "total_minor INTEGER NOT NULL "
                "CHECK (total_minor >= 0 "
                "AND discount_minor <= subtotal_minor "
                "AND total_minor = subtotal_minor - discount_minor + tax_minor),"
                "reason TEXT,"
                "notes TEXT,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(sale_id) REFERENCES sales(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(customer_id) REFERENCES customers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_sales_returns_sale_id "
                "ON sales_returns(sale_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_returns_customer_id "
                "ON sales_returns(customer_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_returns_status "
                "ON sales_returns(status);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_returns_return_date "
                "ON sales_returns(return_date);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_returns_expiration "
                "ON sales_returns(status, expires_at);"),
            QStringLiteral(
                "CREATE TABLE sales_return_items ("
                "id INTEGER PRIMARY KEY,"
                "sales_return_id INTEGER NOT NULL,"
                "sale_item_id INTEGER NOT NULL,"
                "product_id INTEGER NOT NULL,"
                "quantity INTEGER NOT NULL "
                "CHECK (quantity > 0),"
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
                "FOREIGN KEY(sales_return_id) REFERENCES sales_returns(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(sale_item_id) REFERENCES sale_items(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_sales_return_items_parent "
                "ON sales_return_items(sales_return_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_return_items_sale_item "
                "ON sales_return_items(sale_item_id);"),
            QStringLiteral(
                "CREATE INDEX idx_sales_return_items_product "
                "ON sales_return_items(product_id);"),
            QStringLiteral(
                "CREATE TABLE purchase_returns ("
                "id INTEGER PRIMARY KEY,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "purchase_id INTEGER NOT NULL,"
                "supplier_id INTEGER,"
                "created_by INTEGER NOT NULL,"
                "return_date TEXT NOT NULL,"
                "status TEXT NOT NULL "
                "CHECK (status IN ('DRAFT','COMPLETED','CANCELLED')),"
                "subtotal_minor INTEGER NOT NULL CHECK (subtotal_minor >= 0),"
                "tax_minor INTEGER NOT NULL DEFAULT 0 CHECK (tax_minor >= 0),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 CHECK (discount_minor >= 0),"
                "total_minor INTEGER NOT NULL "
                "CHECK (total_minor >= 0 "
                "AND discount_minor <= subtotal_minor "
                "AND total_minor = subtotal_minor - discount_minor + tax_minor),"
                "reason TEXT,"
                "notes TEXT,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(purchase_id) REFERENCES purchases(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(supplier_id) REFERENCES suppliers(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_returns_purchase_id "
                "ON purchase_returns(purchase_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_returns_supplier_id "
                "ON purchase_returns(supplier_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_returns_status "
                "ON purchase_returns(status);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_returns_return_date "
                "ON purchase_returns(return_date);"),
            QStringLiteral(
                "CREATE TABLE purchase_return_items ("
                "id INTEGER PRIMARY KEY,"
                "purchase_return_id INTEGER NOT NULL,"
                "purchase_item_id INTEGER NOT NULL,"
                "product_id INTEGER NOT NULL,"
                "quantity INTEGER NOT NULL CHECK (quantity > 0),"
                "unit_cost_minor INTEGER NOT NULL "
                "CHECK (unit_cost_minor >= 0),"
                "tax_rate_basis_points INTEGER NOT NULL DEFAULT 0 "
                "CHECK (tax_rate_basis_points >= 0 "
                "AND tax_rate_basis_points <= 10000),"
                "discount_minor INTEGER NOT NULL DEFAULT 0 "
                "CHECK (discount_minor >= 0),"
                "line_total_minor INTEGER NOT NULL "
                "CHECK (line_total_minor >= 0 "
                "AND discount_minor <= quantity * unit_cost_minor),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(purchase_return_id) REFERENCES purchase_returns(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(purchase_item_id) REFERENCES purchase_items(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(product_id) REFERENCES products(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_return_items_parent "
                "ON purchase_return_items(purchase_return_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_return_items_purchase_item "
                "ON purchase_return_items(purchase_item_id);"),
            QStringLiteral(
                "CREATE INDEX idx_purchase_return_items_product "
                "ON purchase_return_items(product_id);"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_returns_require_completed_sale "
                "BEFORE INSERT ON sales_returns "
                "WHEN (SELECT status FROM sales WHERE id=NEW.sale_id) <> 'COMPLETED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'sales returns require a completed sale'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_returns_customer_consistency "
                "BEFORE INSERT ON sales_returns "
                "WHEN NEW.customer_id IS NOT NULL "
                "AND NEW.customer_id <> "
                "(SELECT customer_id FROM sales WHERE id=NEW.sale_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'sales return customer does not match the sale'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_returns_require_received_purchase "
                "BEFORE INSERT ON purchase_returns "
                "WHEN (SELECT status FROM purchases WHERE id=NEW.purchase_id) <> 'RECEIVED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'purchase returns require a received purchase'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_returns_supplier_consistency "
                "BEFORE INSERT ON purchase_returns "
                "WHEN NEW.supplier_id IS NOT NULL "
                "AND NEW.supplier_id <> "
                "(SELECT supplier_id FROM purchases WHERE id=NEW.purchase_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'purchase return supplier does not match the purchase'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_returns_prevent_finalized_update "
                "BEFORE UPDATE ON sales_returns "
                "WHEN NOT ("
                "OLD.status='DRAFT' "
                "OR (OLD.status='PENDING_ACCEPTANCE' "
                "AND NEW.status IN ('COMPLETED','CANCELLED','EXPIRED'))"
                ") "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized sales return records cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_returns_prevent_delete "
                "BEFORE DELETE ON sales_returns "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft sales return records cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_returns_prevent_finalized_update "
                "BEFORE UPDATE ON purchase_returns "
                "WHEN NOT ("
                "OLD.status='DRAFT' "
                "OR (OLD.status='DRAFT' "
                "AND NEW.status IN ('COMPLETED','CANCELLED'))"
                ") "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized purchase return records cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_returns_prevent_delete "
                "BEFORE DELETE ON purchase_returns "
                "WHEN OLD.status <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft purchase return records cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_require_draft "
                "BEFORE INSERT ON sales_return_items "
                "WHEN (SELECT status FROM sales_returns "
                "WHERE id=NEW.sales_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'sales return items require a draft return'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_line_consistency "
                "BEFORE INSERT ON sales_return_items "
                "WHEN "
                "(SELECT si.sale_id FROM sale_items si "
                "WHERE si.id=NEW.sale_item_id) "
                "<> (SELECT sr.sale_id FROM sales_returns sr "
                "WHERE sr.id=NEW.sales_return_id) "
                "OR NEW.product_id <> "
                "(SELECT si.product_id FROM sale_items si "
                "WHERE si.id=NEW.sale_item_id) "
                "OR NEW.unit_selling_price_minor <> "
                "(SELECT si.unit_selling_price_minor FROM sale_items si "
                "WHERE si.id=NEW.sale_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'sales return item does not match the original sale item'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_quantity_limit "
                "BEFORE INSERT ON sales_return_items "
                "WHEN COALESCE((SELECT SUM(sri.quantity) "
                "FROM sales_return_items sri "
                "JOIN sales_returns sr ON sr.id=sri.sales_return_id "
                "WHERE sri.sale_item_id=NEW.sale_item_id "
                "AND sr.status NOT IN ('CANCELLED','EXPIRED')),0)"
                "+ NEW.quantity "
                "> (SELECT quantity FROM sale_items WHERE id=NEW.sale_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'returned quantity exceeds the original sale quantity'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_prevent_update "
                "BEFORE UPDATE ON sales_return_items "
                "WHEN (SELECT status FROM sales_returns "
                "WHERE id=OLD.sales_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft sales return items cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_prevent_delete "
                "BEFORE DELETE ON sales_return_items "
                "WHEN (SELECT status FROM sales_returns "
                "WHERE id=OLD.sales_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft sales return items cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_require_draft "
                "BEFORE INSERT ON purchase_return_items "
                "WHEN (SELECT status FROM purchase_returns "
                "WHERE id=NEW.purchase_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'purchase return items require a draft return'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_line_consistency "
                "BEFORE INSERT ON purchase_return_items "
                "WHEN "
                "(SELECT pi.purchase_id FROM purchase_items pi "
                "WHERE pi.id=NEW.purchase_item_id) "
                "<> (SELECT pr.purchase_id FROM purchase_returns pr "
                "WHERE pr.id=NEW.purchase_return_id) "
                "OR NEW.product_id <> "
                "(SELECT pi.product_id FROM purchase_items pi "
                "WHERE pi.id=NEW.purchase_item_id) "
                "OR NEW.unit_cost_minor <> "
                "(SELECT pi.unit_purchase_price_minor FROM purchase_items pi "
                "WHERE pi.id=NEW.purchase_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'purchase return item does not match the original purchase item'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_quantity_limit "
                "BEFORE INSERT ON purchase_return_items "
                "WHEN COALESCE((SELECT SUM(pri.quantity) "
                "FROM purchase_return_items pri "
                "JOIN purchase_returns pr ON pr.id=pri.purchase_return_id "
                "WHERE pri.purchase_item_id=NEW.purchase_item_id "
                "AND pr.status <> 'CANCELLED'),0)"
                "+ NEW.quantity "
                "> (SELECT quantity FROM purchase_items WHERE id=NEW.purchase_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'returned quantity exceeds the original purchase quantity'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_prevent_update "
                "BEFORE UPDATE ON purchase_return_items "
                "WHEN (SELECT status FROM purchase_returns "
                "WHERE id=OLD.purchase_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft purchase return items cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_prevent_delete "
                "BEFORE DELETE ON purchase_return_items "
                "WHEN (SELECT status FROM purchase_returns "
                "WHERE id=OLD.purchase_return_id) <> 'DRAFT' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'non-draft purchase return items cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_sales_return_items_update_quantity_limit "
                "BEFORE UPDATE ON sales_return_items "
                "WHEN (SELECT status FROM sales_returns "
                "WHERE id=NEW.sales_return_id)='DRAFT' "
                "AND COALESCE((SELECT SUM(sri.quantity) "
                "FROM sales_return_items sri "
                "JOIN sales_returns sr ON sr.id=sri.sales_return_id "
                "WHERE sri.sale_item_id=NEW.sale_item_id "
                "AND sr.status NOT IN ('CANCELLED','EXPIRED') "
                "AND sri.id<>OLD.id),0) + NEW.quantity "
                "> (SELECT quantity FROM sale_items "
                "WHERE id=NEW.sale_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'updated sales return quantity exceeds the original quantity'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_purchase_return_items_update_quantity_limit "
                "BEFORE UPDATE ON purchase_return_items "
                "WHEN (SELECT status FROM purchase_returns "
                "WHERE id=NEW.purchase_return_id)='DRAFT' "
                "AND COALESCE((SELECT SUM(pri.quantity) "
                "FROM purchase_return_items pri "
                "JOIN purchase_returns pr ON pr.id=pri.purchase_return_id "
                "WHERE pri.purchase_item_id=NEW.purchase_item_id "
                "AND pr.status <> 'CANCELLED' "
                "AND pri.id<>OLD.id),0) + NEW.quantity "
                "> (SELECT quantity FROM purchase_items "
                "WHERE id=NEW.purchase_item_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'updated purchase return quantity exceeds the original quantity'); "
                "END;")
        }
    };
}

} // namespace smartstock
