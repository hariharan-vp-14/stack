#include "smartstock/services/CatalogService.h"

#include "smartstock/repositories/CategoryRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

CatalogService::CatalogService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> CatalogService::createCategory(
    const QString& name,
    const QString& description,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }
    return CategoryRepository(m_connectionName).createCategory(
        name,
        description,
        isActive);
}

RepositoryResult<void> CatalogService::updateCategory(
    int id,
    const QString& name,
    const QString& description,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    return CategoryRepository(m_connectionName).updateCategory(
        id,
        name,
        description,
        isActive);
}

RepositoryResult<int> CatalogService::createProduct(
    const QString& sku,
    const QString& barcode,
    const QString& name,
    const QString& description,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int initialStockQuantity,
    int lowStockThreshold,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }
    return ProductRepository(m_connectionName).createProduct(
        sku,
        barcode,
        name,
        description,
        categoryId,
        purchasePriceMinor,
        sellingPriceMinor,
        initialStockQuantity,
        lowStockThreshold,
        isActive);
}

RepositoryResult<void> CatalogService::updateProduct(
    int id,
    const QString& sku,
    const QString& barcode,
    const QString& name,
    const QString& description,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int lowStockThreshold,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    return ProductRepository(m_connectionName).updateProduct(
        id,
        sku,
        barcode,
        name,
        description,
        categoryId,
        purchasePriceMinor,
        sellingPriceMinor,
        lowStockThreshold,
        isActive);
}

} // namespace smartstock
