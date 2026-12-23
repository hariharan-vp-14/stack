#pragma once

#include "smartstock/models/Product.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class ProductRepository
{
public:
    explicit ProductRepository(
        QString connectionName = QStringLiteral("smartstock"));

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

    [[nodiscard]] RepositoryResult<Product> findById(int id) const;
    [[nodiscard]] RepositoryResult<Product> findBySku(
        const QString& sku) const;
    [[nodiscard]] RepositoryResult<std::vector<Product>> findByName(
        const QString& name) const;
    [[nodiscard]] RepositoryResult<std::vector<Product>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Product>> findByCategoryId(
        int categoryId) const;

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

    [[nodiscard]] RepositoryResult<void> deleteProduct(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;
    [[nodiscard]] RepositoryResult<bool> skuExists(
        const QString& sku) const;
    [[nodiscard]] RepositoryResult<bool> nameExists(
        const QString& name) const;

private:
    [[nodiscard]] bool validateRequiredText(
        const QString& value,
        const QString& fieldName,
        QString& error) const;
    [[nodiscard]] bool validateCreateData(
        const QString& sku,
        const QString& name,
        int categoryId,
        qlonglong purchasePriceMinor,
        qlonglong sellingPriceMinor,
        int initialStockQuantity,
        int lowStockThreshold,
        QString& error) const;
    [[nodiscard]] RepositoryResult<bool> categoryExists(
        int categoryId) const;
    [[nodiscard]] Product productFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
