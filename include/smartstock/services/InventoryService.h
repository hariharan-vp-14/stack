#pragma once

#include "smartstock/repositories/RepositoryResult.h"

#include <QString>

namespace smartstock {

class AuthorizationService;

class InventoryService
{
public:
    explicit InventoryService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> requestAdjustment(
        int productId,
        int quantityChange,
        const QString& reason,
        int thresholdQuantityUnits = 0);
    [[nodiscard]] RepositoryResult<void> completeAdjustment(
        int adjustmentRequestId);
    [[nodiscard]] RepositoryResult<bool> reconcileProduct(
        int productId);
    [[nodiscard]] RepositoryResult<bool> reconcileAll();

private:
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
