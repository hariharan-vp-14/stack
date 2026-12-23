#pragma once

#include <QString>

namespace smartstock {

class PurchaseItem
{
public:
    PurchaseItem() = default;
    PurchaseItem(
        int id,
        int purchaseId,
        int productId,
        int quantity,
        qlonglong unitPurchasePriceMinor,
        int taxRateBasisPoints,
        qlonglong discountMinor,
        qlonglong lineTotalMinor,
        QString createdAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int purchaseId() const;
    [[nodiscard]] int productId() const;
    [[nodiscard]] int quantity() const;
    [[nodiscard]] qlonglong unitPurchasePriceMinor() const;
    [[nodiscard]] int taxRateBasisPoints() const;
    [[nodiscard]] qlonglong discountMinor() const;
    [[nodiscard]] qlonglong lineTotalMinor() const;
    [[nodiscard]] const QString& createdAt() const;

private:
    int m_id = 0;
    int m_purchaseId = 0;
    int m_productId = 0;
    int m_quantity = 0;
    qlonglong m_unitPurchasePriceMinor = 0;
    int m_taxRateBasisPoints = 0;
    qlonglong m_discountMinor = 0;
    qlonglong m_lineTotalMinor = 0;
    QString m_createdAt;
};

} // namespace smartstock
