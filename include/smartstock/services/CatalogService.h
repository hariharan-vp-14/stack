#pragma once

#include "smartstock/repositories/RepositoryResult.h"

#include <QString>

namespace smartstock {

class AuthorizationService;

class CatalogService
{
public:
    explicit CatalogService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createCategory(
        const QString& name,
        const QString& description,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<void> updateCategory(
        int id,
        const QString& name,
        const QString& description,
        bool isActive);

    [[nodiscard]] RepositoryResult<int> createProduct(
        const QString& sku,
        const QString& barcode,
        const QString& name,
        const QString& description,
        int categoryId,
        qlonglong purchasePriceMinor,
        qlonglong sellingPriceMinor,
        int initialStockQuantity,
        int lowStockThreshold,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<void> updateProduct(
        int id,
        const QString& sku,
        const QString& barcode,
        const QString& name,
        const QString& description,
        int categoryId,
        qlonglong purchasePriceMinor,
        qlonglong sellingPriceMinor,
        int lowStockThreshold,
        bool isActive);

private:
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
