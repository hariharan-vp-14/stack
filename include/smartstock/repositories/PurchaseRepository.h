#pragma once

#include "smartstock/models/Purchase.h"
#include "smartstock/models/PurchaseItem.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class PurchaseRepository
{
public:
    explicit PurchaseRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createPurchase(
        int supplierId,
        const QString& referenceNumber,
        int createdBy,
        const QString& purchaseDate,
        const QString& status,
        qlonglong subtotalMinor,
        qlonglong taxMinor,
        qlonglong discountMinor,
        qlonglong totalMinor,
        const QString& notes);

    [[nodiscard]] RepositoryResult<Purchase> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Purchase>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Purchase>> findBySupplierId(
        int supplierId) const;
    [[nodiscard]] RepositoryResult<std::vector<Purchase>> findByStatus(
        const QString& status) const;
    [[nodiscard]] RepositoryResult<std::vector<PurchaseItem>>
        findItemsByPurchaseId(int purchaseId) const;

    [[nodiscard]] RepositoryResult<void> updatePurchase(
        int id,
        int supplierId,
        const QString& referenceNumber,
        const QString& purchaseDate,
        const QString& status,
        qlonglong subtotalMinor,
        qlonglong taxMinor,
        qlonglong discountMinor,
        qlonglong totalMinor,
        const QString& notes);

    [[nodiscard]] RepositoryResult<int> addPurchaseItem(
        int purchaseId,
        int productId,
        int quantity,
        qlonglong unitPurchasePriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor);
    [[nodiscard]] RepositoryResult<void> updatePurchaseItem(
        int itemId,
        int productId,
        int quantity,
        qlonglong unitPurchasePriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor);
    [[nodiscard]] RepositoryResult<void> removePurchaseItem(int itemId);
    [[nodiscard]] RepositoryResult<void> deletePurchase(int id);

private:
    [[nodiscard]] bool validateStatus(
        const QString& status,
        QString& error) const;
    [[nodiscard]] bool validatePurchaseData(
        int supplierId,
        const QString& referenceNumber,
        int createdBy,
        const QString& purchaseDate,
        const QString& status,
        qlonglong subtotalMinor,
        qlonglong taxMinor,
        qlonglong discountMinor,
        qlonglong totalMinor,
        QString& error) const;
    [[nodiscard]] bool validateItemData(
        int purchaseId,
        int productId,
        int quantity,
        qlonglong unitPurchasePriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor,
        QString& error) const;
    [[nodiscard]] RepositoryResult<bool> purchaseExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> supplierExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> userExists(int id) const;
    [[nodiscard]] RepositoryResult<bool> productExists(int id) const;
    [[nodiscard]] RepositoryResult<int> findDraftPurchaseIdByItem(
        int itemId) const;
    [[nodiscard]] RepositoryResult<void> recalculatePurchaseTotals(
        QSqlDatabase& database,
        int purchaseId,
        qlonglong taxMinor,
        qlonglong discountMinor);
    [[nodiscard]] Purchase purchaseFromQuery(
        const QSqlQuery& query) const;
    [[nodiscard]] PurchaseItem purchaseItemFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
