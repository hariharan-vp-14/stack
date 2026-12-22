#include "smartstock/database/migrations/PaymentsAndRefundsMigration.h"

namespace smartstock {

Migration PaymentsAndRefundsMigration::migration()
{
    return {
        6,
        QStringLiteral("create_payments_and_refunds"),
        {
            QStringLiteral(
                "CREATE TABLE payments ("
                "id INTEGER PRIMARY KEY,"
                "sale_id INTEGER,"
                "purchase_id INTEGER,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "amount_minor INTEGER NOT NULL CHECK (amount_minor > 0),"
                "payment_method TEXT NOT NULL "
                "CHECK (payment_method IN ('CASH', 'CARD', 'BANK_TRANSFER', 'OTHER')),"
                "status TEXT NOT NULL "
                "CHECK (status IN ('PENDING', 'COMPLETED', 'FAILED', 'VOIDED')),"
                "payment_date TEXT NOT NULL,"
                "transaction_reference TEXT,"
                "notes TEXT,"
                "created_by INTEGER NOT NULL,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "updated_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "CHECK ((sale_id IS NOT NULL AND purchase_id IS NULL)"
                " OR (sale_id IS NULL AND purchase_id IS NOT NULL)),"
                "FOREIGN KEY(sale_id) REFERENCES sales(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(purchase_id) REFERENCES purchases(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_payments_sale_id ON payments(sale_id);"),
            QStringLiteral(
                "CREATE INDEX idx_payments_purchase_id ON payments(purchase_id);"),
            QStringLiteral(
                "CREATE INDEX idx_payments_status ON payments(status);"),
            QStringLiteral(
                "CREATE INDEX idx_payments_payment_date ON payments(payment_date);"),
            QStringLiteral(
                "CREATE UNIQUE INDEX idx_payments_reference_number "
                "ON payments(reference_number);"),
            QStringLiteral(
                "CREATE TABLE refunds ("
                "id INTEGER PRIMARY KEY,"
                "original_payment_id INTEGER NOT NULL,"
                "reference_number TEXT NOT NULL UNIQUE,"
                "amount_minor INTEGER NOT NULL CHECK (amount_minor > 0),"
                "refund_method TEXT NOT NULL "
                "CHECK (refund_method IN ('CASH', 'CARD', 'BANK_TRANSFER', 'OTHER')),"
                "status TEXT NOT NULL "
                "CHECK (status IN ('PENDING', 'COMPLETED', 'FAILED')),"
                "reason TEXT NOT NULL,"
                "refund_date TEXT NOT NULL,"
                "notes TEXT,"
                "created_by INTEGER NOT NULL,"
                "created_at TEXT NOT NULL "
                "DEFAULT (strftime('%Y-%m-%dT%H:%M:%SZ', 'now')),"
                "FOREIGN KEY(original_payment_id) REFERENCES payments(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT,"
                "FOREIGN KEY(created_by) REFERENCES users(id)"
                " ON UPDATE RESTRICT ON DELETE RESTRICT"
                ");"),
            QStringLiteral(
                "CREATE INDEX idx_refunds_original_payment_id "
                "ON refunds(original_payment_id);"),
            QStringLiteral(
                "CREATE INDEX idx_refunds_status ON refunds(status);"),
            QStringLiteral(
                "CREATE INDEX idx_refunds_refund_date ON refunds(refund_date);"),
            QStringLiteral(
                "CREATE INDEX idx_refunds_created_by ON refunds(created_by);"),
            QStringLiteral(
                "CREATE TRIGGER trg_payments_prevent_completed_sale_overpayment "
                "BEFORE INSERT ON payments "
                "WHEN NEW.status='COMPLETED' AND NEW.sale_id IS NOT NULL "
                "AND COALESCE((SELECT SUM(amount_minor) FROM payments "
                "WHERE sale_id=NEW.sale_id AND status='COMPLETED'),0)"
                "+ NEW.amount_minor > "
                "(SELECT total_minor FROM sales WHERE id=NEW.sale_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'payment would exceed the sale total'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_payments_prevent_completed_purchase_overpayment "
                "BEFORE INSERT ON payments "
                "WHEN NEW.status='COMPLETED' AND NEW.purchase_id IS NOT NULL "
                "AND COALESCE((SELECT SUM(amount_minor) FROM payments "
                "WHERE purchase_id=NEW.purchase_id AND status='COMPLETED'),0)"
                "+ NEW.amount_minor > "
                "(SELECT total_minor FROM purchases WHERE id=NEW.purchase_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'payment would exceed the purchase total'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_payments_prevent_completed_update "
                "BEFORE UPDATE ON payments "
                "WHEN OLD.status='COMPLETED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'completed payment records cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_payments_prevent_delete "
                "BEFORE DELETE ON payments "
                "BEGIN "
                "SELECT RAISE(ABORT, 'payment records cannot be deleted'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_payment_status_completed_sale_limit "
                "BEFORE UPDATE ON payments "
                "WHEN OLD.status <> 'COMPLETED' AND NEW.status='COMPLETED'"
                " AND NEW.sale_id IS NOT NULL "
                "AND COALESCE((SELECT SUM(amount_minor) FROM payments "
                "WHERE sale_id=NEW.sale_id AND status='COMPLETED'"
                " AND id <> OLD.id),0) + NEW.amount_minor "
                "> (SELECT total_minor FROM sales WHERE id=NEW.sale_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'payment would exceed the sale total'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_payment_status_completed_purchase_limit "
                "BEFORE UPDATE ON payments "
                "WHEN OLD.status <> 'COMPLETED' AND NEW.status='COMPLETED'"
                " AND NEW.purchase_id IS NOT NULL "
                "AND COALESCE((SELECT SUM(amount_minor) FROM payments "
                "WHERE purchase_id=NEW.purchase_id AND status='COMPLETED'"
                " AND id <> OLD.id),0) + NEW.amount_minor "
                "> (SELECT total_minor FROM purchases WHERE id=NEW.purchase_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'payment would exceed the purchase total'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_refunds_require_completed_payment "
                "BEFORE INSERT ON refunds "
                "WHEN (SELECT status FROM payments "
                "WHERE id=NEW.original_payment_id) <> 'COMPLETED' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'refund requires a completed payment'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_refunds_completed_limit "
                "BEFORE INSERT ON refunds "
                "WHEN NEW.status='COMPLETED' "
                "AND COALESCE((SELECT SUM(amount_minor) FROM refunds "
                "WHERE original_payment_id=NEW.original_payment_id "
                "AND status='COMPLETED'),0) + NEW.amount_minor "
                "> (SELECT amount_minor FROM payments "
                "WHERE id=NEW.original_payment_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'refund would exceed the original payment'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_refunds_finalize_limit "
                "BEFORE UPDATE ON refunds "
                "WHEN OLD.status='PENDING' AND NEW.status='COMPLETED' "
                "AND COALESCE((SELECT SUM(amount_minor) FROM refunds "
                "WHERE original_payment_id=NEW.original_payment_id "
                "AND status='COMPLETED' AND id<>OLD.id),0)"
                "+ NEW.amount_minor "
                "> (SELECT amount_minor FROM payments "
                "WHERE id=NEW.original_payment_id) "
                "BEGIN "
                "SELECT RAISE(ABORT, 'refund would exceed the original payment'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_refunds_prevent_finalized_update "
                "BEFORE UPDATE ON refunds "
                "WHEN OLD.status <> 'PENDING' "
                "BEGIN "
                "SELECT RAISE(ABORT, 'finalized refund records cannot be modified'); "
                "END;"),
            QStringLiteral(
                "CREATE TRIGGER trg_refunds_prevent_delete "
                "BEFORE DELETE ON refunds "
                "BEGIN "
                "SELECT RAISE(ABORT, 'refund records cannot be deleted'); "
                "END;")
        }
    };
}

} // namespace smartstock
