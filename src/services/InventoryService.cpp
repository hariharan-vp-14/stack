#include "smartstock/services/InventoryService.h"

#include "smartstock/repositories/InventoryRepository.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

InventoryService::InventoryService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> InventoryService::requestAdjustment(
    int productId,
    int quantityChange,
    const QString& reason,
    int thresholdQuantityUnits)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }

    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<int>::failureResult(actor.error);
    }

    return InventoryRepository(m_connectionName).requestStockAdjustment(
        productId,
        quantityChange,
        reason,
        actor.value.id(),
        thresholdQuantityUnits,
        actor.value.id());
}

RepositoryResult<void> InventoryService::completeAdjustment(
    int adjustmentRequestId)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }

    const auto actor = m_authorization.currentActor();
    if (!actor.success) {
        return RepositoryResult<void>::failureResult(actor.error);
    }

    return InventoryRepository(
        m_connectionName).completeStockAdjustmentRequest(
            adjustmentRequestId,
            actor.value.id());
}

RepositoryResult<bool> InventoryService::reconcileProduct(
    int productId)
{
    const auto authorization =
        m_authorization.requireAuthenticated();
    if (!authorization.success) {
        return RepositoryResult<bool>::failureResult(
            authorization.error);
    }
    return InventoryRepository(
        m_connectionName).reconcileProductStock(productId);
}

RepositoryResult<bool> InventoryService::reconcileAll()
{
    const auto authorization =
        m_authorization.requireAuthenticated();
    if (!authorization.success) {
        return RepositoryResult<bool>::failureResult(
            authorization.error);
    }
    return InventoryRepository(
        m_connectionName).reconcileAllStock();
}

} // namespace smartstock
