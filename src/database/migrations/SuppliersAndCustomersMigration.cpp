#include "smartstock/database/migrations/SuppliersAndCustomersMigration.h"

namespace smartstock {

Migration SuppliersAndCustomersMigration::migration()
{
    return {
        3,
        QStringLiteral("create_suppliers_and_customers"),
        {
            QStringLiteral(
                "CREATE TABLE suppliers ("
                "id INTEGER PRIMARY KEY,"
                "name TEXT NOT NULL,"
                "contact_person TEXT,"
                "email TEXT,"
                "phone TEXT,"
                "address TEXT,"
                "tax_registration_number TEXT,"
                "notes TEXT,"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1)),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_suppliers_name ON suppliers(name);"),
            QStringLiteral(
                "CREATE INDEX idx_suppliers_email ON suppliers(email);"),
            QStringLiteral(
                "CREATE INDEX idx_suppliers_phone ON suppliers(phone);"),
            QStringLiteral(
                "CREATE INDEX idx_suppliers_is_active "
                "ON suppliers(is_active);"),
            QStringLiteral(
                "CREATE TABLE customers ("
                "id INTEGER PRIMARY KEY,"
                "name TEXT NOT NULL,"
                "email TEXT,"
                "phone TEXT,"
                "address TEXT,"
                "tax_registration_number TEXT,"
                "notes TEXT,"
                "is_active INTEGER NOT NULL DEFAULT 1 "
                "CHECK (is_active IN (0, 1)),"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now'))"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_customers_name ON customers(name);"),
            QStringLiteral(
                "CREATE INDEX idx_customers_email ON customers(email);"),
            QStringLiteral(
                "CREATE INDEX idx_customers_phone ON customers(phone);"),
            QStringLiteral(
                "CREATE INDEX idx_customers_is_active "
                "ON customers(is_active);")
        }
    };
}

} // namespace smartstock
