#include "smartstock/repositories/InventoryRepository.h"

#include <QVariant>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <limits>
#include <utility>

namespace smartstock {

InventoryRepository::InventoryRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> InventoryRepository::getStockByProductId(int productId) const
{
    if (productId <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT stock_quantity FROM products WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), productId);
    if (!query.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to retrieve stock: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Product was not found."));
    }
    return RepositoryResult<int>::successResult(query.value(0).toInt());
}

InventoryMovement InventoryRepository::movementFromQuery(
    const QSqlQuery& query) const
{
    return InventoryMovement(
        query.value(0).toInt(),
        query.value(1).toInt(),
        query.value(2).toString(),
        query.value(3).toString(),
        query.value(4).toInt(),
        query.value(5).toInt(),
        query.value(6).toInt(),
        query.value(7).toInt(),
        query.value(8).isNull() ? QString() : query.value(8).toString(),
        query.value(9).isNull() ? 0 : query.value(9).toInt(),
        query.value(10).isNull() ? 0 : query.value(10).toInt(),
        query.value(11).toString(),
        query.value(12).toString(),
        query.value(13).isNull() ? 0 : query.value(13).toInt(),
        query.value(14).isNull() ? QString() : query.value(14).toString(),
        query.value(15).isNull() ? QString() : query.value(15).toString(),
        query.value(16).toString());
}

RepositoryResult<InventoryMovement> InventoryRepository::findMovementById(
    int id) const
{
    if (id <= 0) {
        return RepositoryResult<InventoryMovement>::failureResult(
            QStringLiteral("Inventory movement ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<InventoryMovement>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, product_id, movement_type, direction, quantity, "
        "quantity_change, quantity_before, quantity_after, source_type, "
        "source_id, source_item_id, source_key, movement_date, created_by, "
        "reason, notes, created_at "
        "FROM inventory_movements WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<InventoryMovement>::failureResult(
            QStringLiteral("Failed to retrieve inventory movement: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<InventoryMovement>::failureResult(
            QStringLiteral("Inventory movement was not found."));
    }
    return RepositoryResult<InventoryMovement>::successResult(
        movementFromQuery(query));
}

RepositoryResult<std::vector<InventoryMovement>>
InventoryRepository::findAllMovements() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, product_id, movement_type, direction, quantity, "
            "quantity_change, quantity_before, quantity_after, source_type, "
            "source_id, source_item_id, source_key, movement_date, created_by, "
            "reason, notes, created_at "
            "FROM inventory_movements ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Failed to retrieve inventory movements: %1")
                .arg(query.lastError().text()));
    }
    std::vector<InventoryMovement> movements;
    while (query.next()) {
        movements.push_back(movementFromQuery(query));
    }
    return RepositoryResult<std::vector<InventoryMovement>>::successResult(
        std::move(movements));
}

RepositoryResult<std::vector<InventoryMovement>>
InventoryRepository::findMovementsByProductId(int productId) const
{
    if (productId <= 0) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, product_id, movement_type, direction, quantity, "
        "quantity_change, quantity_before, quantity_after, source_type, "
        "source_id, source_item_id, source_key, movement_date, created_by, "
        "reason, notes, created_at "
        "FROM inventory_movements WHERE product_id=:product_id "
        "ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":product_id"), productId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Failed to retrieve inventory movements: %1")
                .arg(query.lastError().text()));
    }
    std::vector<InventoryMovement> movements;
    while (query.next()) {
        movements.push_back(movementFromQuery(query));
    }
    return RepositoryResult<std::vector<InventoryMovement>>::successResult(
        std::move(movements));
}

bool InventoryRepository::validateMovementType(
    const QString& movementType,
    QString& error) const
{
    const QString normalized = movementType.trimmed().toUpper();
    if (normalized != QStringLiteral("OPENING_STOCK") &&
        normalized != QStringLiteral("PURCHASE_RECEIPT") &&
        normalized != QStringLiteral("SALE") &&
        normalized != QStringLiteral("SALES_RETURN") &&
        normalized != QStringLiteral("PURCHASE_RETURN") &&
        normalized != QStringLiteral("STOCK_ADJUSTMENT_IN") &&
        normalized != QStringLiteral("STOCK_ADJUSTMENT_OUT") &&
        normalized != QStringLiteral("MANUAL_ADJUSTMENT") &&
        normalized != QStringLiteral("CYCLE_COUNT")) {
        error = QStringLiteral("Invalid inventory movement type.");
        return false;
    }
    return true;
}

RepositoryResult<std::vector<InventoryMovement>>
InventoryRepository::findMovementsByType(
    const QString& movementType) const
{
    QString error;
    if (!validateMovementType(movementType, error)) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, product_id, movement_type, direction, quantity, "
        "quantity_change, quantity_before, quantity_after, source_type, "
        "source_id, source_item_id, source_key, movement_date, created_by, "
        "reason, notes, created_at "
        "FROM inventory_movements WHERE movement_type=:movement_type "
        "ORDER BY id ASC;"));
    query.bindValue(
        QStringLiteral(":movement_type"),
        movementType.trimmed().toUpper());
    if (!query.exec()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Failed to retrieve inventory movements: %1")
                .arg(query.lastError().text()));
    }
    std::vector<InventoryMovement> movements;
    while (query.next()) {
        movements.push_back(movementFromQuery(query));
    }
    return RepositoryResult<std::vector<InventoryMovement>>::successResult(
        std::move(movements));
}

RepositoryResult<std::vector<InventoryMovement>>
InventoryRepository::findMovementsBySource(
    const QString& sourceType,
    int sourceId,
    int sourceItemId) const
{
    if (sourceType.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Source type is required."));
    }
    if (sourceId <= 0) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Source ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (sourceItemId > 0) {
        query.prepare(QStringLiteral(
            "SELECT id, product_id, movement_type, direction, quantity, "
            "quantity_change, quantity_before, quantity_after, source_type, "
            "source_id, source_item_id, source_key, movement_date, created_by, "
            "reason, notes, created_at "
            "FROM inventory_movements "
            "WHERE source_type=:source_type "
            "AND source_id=:source_id "
            "AND source_item_id=:source_item_id "
            "ORDER BY id ASC;"));
        query.bindValue(QStringLiteral(":source_item_id"), sourceItemId);
    } else {
        query.prepare(QStringLiteral(
            "SELECT id, product_id, movement_type, direction, quantity, "
            "quantity_change, quantity_before, quantity_after, source_type, "
            "source_id, source_item_id, source_key, movement_date, created_by, "
            "reason, notes, created_at "
            "FROM inventory_movements "
            "WHERE source_type=:source_type "
            "AND source_id=:source_id "
            "ORDER BY id ASC;"));
    }
    query.bindValue(QStringLiteral(":source_type"), sourceType.trimmed());
    query.bindValue(QStringLiteral(":source_id"), sourceId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Failed to retrieve inventory movements: %1")
                .arg(query.lastError().text()));
    }
    std::vector<InventoryMovement> movements;
    while (query.next()) {
        movements.push_back(movementFromQuery(query));
    }
    return RepositoryResult<std::vector<InventoryMovement>>::successResult(
        std::move(movements));
}

RepositoryResult<std::vector<InventoryMovement>>
InventoryRepository::findMovementsByDateRange(
    const QString& fromDate,
    const QString& toDate) const
{
    if (fromDate.trimmed().isEmpty() || toDate.trimmed().isEmpty()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Both date range bounds are required."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, product_id, movement_type, direction, quantity, "
        "quantity_change, quantity_before, quantity_after, source_type, "
        "source_id, source_item_id, source_key, movement_date, created_by, "
        "reason, notes, created_at "
        "FROM inventory_movements "
        "WHERE movement_date>=:from_date "
        "AND movement_date<=:to_date "
        "ORDER BY movement_date ASC, id ASC;"));
    query.bindValue(QStringLiteral(":from_date"), fromDate.trimmed());
    query.bindValue(QStringLiteral(":to_date"), toDate.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<InventoryMovement>>::failureResult(
            QStringLiteral("Failed to retrieve inventory movements: %1")
                .arg(query.lastError().text()));
    }
    std::vector<InventoryMovement> movements;
    while (query.next()) {
        movements.push_back(movementFromQuery(query));
    }
    return RepositoryResult<std::vector<InventoryMovement>>::successResult(
        std::move(movements));
}

RepositoryResult<bool> InventoryRepository::reconcileProductStock(
    int productId) const
{
    if (productId <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery stock(database);
    stock.prepare(QStringLiteral(
        "SELECT stock_quantity FROM products WHERE id=:id LIMIT 1;"));
    stock.bindValue(QStringLiteral(":id"), productId);
    if (!stock.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to retrieve product stock: %1")
                .arg(stock.lastError().text()));
    }
    if (!stock.next()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product was not found."));
    }
    const int currentStock = stock.value(0).toInt();

    QSqlQuery reconciliation(database);
    reconciliation.prepare(QStringLiteral(
        "SELECT "
        "COALESCE(SUM(quantity_change),0), "
        "(SELECT quantity_after FROM inventory_movements "
        " WHERE product_id=:id ORDER BY id DESC LIMIT 1) "
        "FROM inventory_movements WHERE product_id=:id;"));
    reconciliation.bindValue(QStringLiteral(":id"), productId);
    if (!reconciliation.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to reconcile product stock: %1")
                .arg(reconciliation.lastError().text()));
    }
    if (!reconciliation.next()) {
        return RepositoryResult<bool>::successResult(true);
    }
    const int movementNet = reconciliation.value(0).toInt();
    const QVariant latest = reconciliation.value(1);
    if (latest.isNull()) {
        return RepositoryResult<bool>::successResult(
            currentStock == movementNet);
    }
    const int latestAfter = latest.toInt();
    return RepositoryResult<bool>::successResult(
        currentStock == movementNet &&
        latestAfter == currentStock);
}

RepositoryResult<bool> InventoryRepository::reconcileAllStock() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery products(database);
    if (!products.exec(QStringLiteral(
            "SELECT id FROM products ORDER BY id ASC;"))) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to retrieve products: %1")
                .arg(products.lastError().text()));
    }
    while (products.next()) {
        RepositoryResult<bool> reconciled =
            reconcileProductStock(products.value(0).toInt());
        if (!reconciled.success) {
            return reconciled;
        }
        if (!reconciled.value) {
            return RepositoryResult<bool>::successResult(false);
        }
    }
    return RepositoryResult<bool>::successResult(true);
}

RepositoryResult<int> InventoryRepository::requestStockAdjustment(
    int productId,
    int quantityChange,
    const QString& reason,
    int requestedBy,
    int thresholdQuantityUnits,
    int approvedBy)
{
    if (productId <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    if (quantityChange == 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Requested quantity change cannot be zero."));
    }
    if (reason.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Adjustment reason is required."));
    }
    if (requestedBy <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Requested-by user ID must be greater than zero."));
    }
    if (thresholdQuantityUnits < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Threshold quantity cannot be negative."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    QSqlQuery product(database);
    product.prepare(QStringLiteral(
        "SELECT stock_quantity FROM products WHERE id=:id LIMIT 1;"));
    product.bindValue(QStringLiteral(":id"), productId);
    if (!product.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to validate product: %1")
                .arg(product.lastError().text()));
    }
    if (!product.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Product was not found."));
    }
    const qlonglong resultingStock =
        static_cast<qlonglong>(product.value(0).toInt()) +
        static_cast<qlonglong>(quantityChange);
    if (resultingStock < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Stock adjustment would create negative stock."));
    }
    if (resultingStock > std::numeric_limits<int>::max()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Stock adjustment result exceeds the supported stock range."));
    }

    if (!database.transaction()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to start stock adjustment transaction."));
    }
    const qlonglong absoluteChange =
        quantityChange < 0
            ? -static_cast<qlonglong>(quantityChange)
            : static_cast<qlonglong>(quantityChange);
    const bool canComplete =
        absoluteChange <= thresholdQuantityUnits ||
        approvedBy > 0;
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO stock_adjustment_requests("
        "product_id, requested_quantity_change, reason, requested_by, "
        "approved_by, status, threshold_quantity_units"
        ") VALUES("
        ":product_id, :quantity_change, :reason, :requested_by, "
        ":approved_by, :status, :threshold"
        ");"));
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":quantity_change"), quantityChange);
    query.bindValue(QStringLiteral(":reason"), reason.trimmed());
    query.bindValue(QStringLiteral(":requested_by"), requestedBy);
    query.bindValue(
        QStringLiteral(":approved_by"),
        approvedBy <= 0 ? QVariant() : QVariant(approvedBy));
    query.bindValue(
        QStringLiteral(":status"),
        canComplete
            ? QStringLiteral("COMPLETED")
            : QStringLiteral("PENDING_APPROVAL"));
    query.bindValue(QStringLiteral(":threshold"), thresholdQuantityUnits);
    if (!query.exec()) {
        const QString error =
            QStringLiteral("Failed to create stock adjustment: %1")
                .arg(query.lastError().text());
        if (!database.rollback()) {
            return RepositoryResult<int>::failureResult(
                error + QStringLiteral(" Rollback failed: %1")
                            .arg(database.lastError().text()));
        }
        return RepositoryResult<int>::failureResult(error);
    }
    if (!database.commit()) {
        const QString error =
            QStringLiteral("Failed to commit stock adjustment transaction.");
        if (!database.rollback()) {
            return RepositoryResult<int>::failureResult(
                error + QStringLiteral(" Rollback failed: %1")
                            .arg(database.lastError().text()));
        }
        return RepositoryResult<int>::failureResult(error);
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<void> InventoryRepository::completeStockAdjustmentRequest(
    int adjustmentRequestId,
    int approvedBy)
{
    if (adjustmentRequestId <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Stock adjustment request ID must be greater than zero."));
    }
    if (approvedBy <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Approved-by user ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Inventory repository database connection is not open."));
    }
    if (!database.transaction()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start stock adjustment completion transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE stock_adjustment_requests "
        "SET approved_by=:approved_by, "
        "approved_at=strftime('%Y-%m-%dT%H:%M:%SZ','now'), "
        "status='COMPLETED' "
        "WHERE id=:id "
        "AND status='PENDING_APPROVAL' "
        "AND status<> 'COMPLETED';"));
    query.bindValue(QStringLiteral(":approved_by"), approvedBy);
    query.bindValue(QStringLiteral(":id"), adjustmentRequestId);
    if (!query.exec()) {
        const QString error =
            QStringLiteral("Failed to complete stock adjustment: %1")
                .arg(query.lastError().text());
        if (!database.rollback()) {
            return RepositoryResult<void>::failureResult(
                error + QStringLiteral(" Rollback failed: %1")
                            .arg(database.lastError().text()));
        }
        return RepositoryResult<void>::failureResult(error);
    }
    if (query.numRowsAffected() != 1) {
        if (!database.rollback()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Stock adjustment was not found or already completed. "
                               "Rollback failed: %1")
                    .arg(database.lastError().text()));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Stock adjustment was not found or already completed."));
    }
    if (!database.commit()) {
        const QString error =
            QStringLiteral("Failed to commit stock adjustment completion.");
        if (!database.rollback()) {
            return RepositoryResult<void>::failureResult(
                error + QStringLiteral(" Rollback failed: %1")
                            .arg(database.lastError().text()));
        }
        return RepositoryResult<void>::failureResult(error);
    }
    return RepositoryResult<void>::successResult();
}

} // namespace smartstock
