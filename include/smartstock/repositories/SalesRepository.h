#pragma once

#include "smartstock/models/Sale.h"
#include "smartstock/models/SaleItem.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class SalesRepository
{
public:
    explicit SalesRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createSale(
        const QString& referenceNumber,
        int customerId,
        int createdBy,
        const QString& saleDate,
        const QString& status,
        qlonglong subtotalMinor,
        qlonglong taxMinor,
        qlonglong discountMinor,
        qlonglong totalMinor,
        const QString& notes);
    [[nodiscard]] RepositoryResult<Sale> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Sale>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Sale>> findByCustomerId(
        int customerId) const;
    [[nodiscard]] RepositoryResult<std::vector<Sale>> findByStatus(
        const QString& status) const;
    [[nodiscard]] RepositoryResult<std::vector<SaleItem>>
        findItemsBySaleId(int saleId) const;
    [[nodiscard]] RepositoryResult<void> updateSale(
        int id,
        const QString& referenceNumber,
        int customerId,
        const QString& saleDate,
        const QString& status,
        qlonglong subtotalMinor,
        qlonglong taxMinor,
        qlonglong discountMinor,
        qlonglong totalMinor,
        const QString& notes);
    [[nodiscard]] RepositoryResult<int> addSaleItem(
        int saleId,
        int productId,
        int quantity,
        qlonglong unitSellingPriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor);
    [[nodiscard]] RepositoryResult<void> updateSaleItem(
        int itemId,
        int productId,
        int quantity,
        qlonglong unitSellingPriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor);
    [[nodiscard]] RepositoryResult<void> removeSaleItem(int itemId);
    [[nodiscard]] RepositoryResult<void> deleteSale(int id);

private:
    [[nodiscard]] bool validateStatus(
        const QString& status,
        QString& error) const;
    [[nodiscard]] QString rollbackFailure(
        QSqlDatabase& database,
        const QString& operationError) const;
    [[nodiscard]] RepositoryResult<bool> saleExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> customerExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> userExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> productExists(int id) const;
    [[nodiscard]] RepositoryResult<int> findDraftSaleIdByItem(
        int itemId) const;
    [[nodiscard]] RepositoryResult<void> recalculateSaleTotals(
        QSqlDatabase& database,
        int saleId,
        qlonglong taxMinor,
        qlonglong discountMinor);
    [[nodiscard]] Sale saleFromQuery(const QSqlQuery& query) const;
    [[nodiscard]] SaleItem saleItemFromQuery(const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
