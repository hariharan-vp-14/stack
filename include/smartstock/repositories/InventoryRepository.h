#pragma once

#include "smartstock/models/InventoryMovement.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class InventoryRepository
{
public:
    explicit InventoryRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> getStockByProductId(int productId) const;
    [[nodiscard]] RepositoryResult<InventoryMovement> findMovementById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<InventoryMovement>> findAllMovements() const;
    [[nodiscard]] RepositoryResult<std::vector<InventoryMovement>>
        findMovementsByProductId(int productId) const;
    [[nodiscard]] RepositoryResult<std::vector<InventoryMovement>>
        findMovementsByType(const QString& movementType) const;
    [[nodiscard]] RepositoryResult<std::vector<InventoryMovement>>
        findMovementsBySource(
            const QString& sourceType,
            int sourceId,
            int sourceItemId = 0) const;
    [[nodiscard]] RepositoryResult<std::vector<InventoryMovement>>
        findMovementsByDateRange(
            const QString& fromDate,
            const QString& toDate) const;
    [[nodiscard]] RepositoryResult<bool> reconcileProductStock(int productId) const;
    [[nodiscard]] RepositoryResult<bool> reconcileAllStock() const;

    [[nodiscard]] RepositoryResult<int> requestStockAdjustment(
        int productId,
        int quantityChange,
        const QString& reason,
        int requestedBy,
        int thresholdQuantityUnits,
        int approvedBy = 0);
    [[nodiscard]] RepositoryResult<void> completeStockAdjustmentRequest(
        int adjustmentRequestId,
        int approvedBy);

private:
    [[nodiscard]] bool validateMovementType(
        const QString& movementType,
        QString& error) const;
    [[nodiscard]] InventoryMovement movementFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
