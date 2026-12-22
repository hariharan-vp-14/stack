#include "smartstock/database/migrations/CategoriesAndProductsMigration.h"

namespace smartstock {

Migration CategoriesAndProductsMigration::migration()
{
    return {
        2,
        QStringLiteral("create_categories_and_products"),
        {
            QStringLiteral(
                "CREATE TABLE categories ("
                "id INTEGER PRIMARY KEY,"
                "name TEXT NOT NULL UNIQUE,"
                "description TEXT,"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1)),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_categories_is_active "
                "ON categories(is_active);"),
            QStringLiteral(
                "CREATE INDEX idx_categories_name "
                "ON categories(name);"),
            QStringLiteral(
                "CREATE TABLE products ("
                "id INTEGER PRIMARY KEY,"
                "sku TEXT NOT NULL UNIQUE,"
                "barcode TEXT,"
                "name TEXT NOT NULL,"
                "description TEXT,"
                "category_id INTEGER NOT NULL,"
                "purchase_price_minor INTEGER NOT NULL "
                "CHECK (purchase_price_minor >= 0),"
                "selling_price_minor INTEGER NOT NULL "
                "CHECK (selling_price_minor >= 0),"
                "stock_quantity INTEGER NOT NULL DEFAULT 0 "
                "CHECK (stock_quantity >= 0),"
                "low_stock_threshold INTEGER NOT NULL DEFAULT 0 "
                "CHECK (low_stock_threshold >= 0),"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1)),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(category_id) REFERENCES categories(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE UNIQUE INDEX idx_products_barcode "
                "ON products(barcode) WHERE barcode IS NOT NULL;"),
            QStringLiteral(
                "CREATE INDEX idx_products_sku "
                "ON products(sku);"),
            QStringLiteral(
                "CREATE INDEX idx_products_category_id "
                "ON products(category_id);"),
            QStringLiteral(
                "CREATE INDEX idx_products_is_active "
                "ON products(is_active);")
        }
    };
}

} // namespace smartstock
