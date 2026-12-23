#include "smartstock/models/PurchaseItem.h"

#include <utility>

namespace smartstock {

PurchaseItem::PurchaseItem(
    int id,
    int purchaseId,
    int productId,
    int quantity,
    qlonglong unitPurchasePriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor,
    qlonglong lineTotalMinor,
    QString createdAt)
    : m_id(id),
      m_purchaseId(purchaseId),
      m_productId(productId),
      m_quantity(quantity),
      m_unitPurchasePriceMinor(unitPurchasePriceMinor),
      m_taxRateBasisPoints(taxRateBasisPoints),
      m_discountMinor(discountMinor),
      m_lineTotalMinor(lineTotalMinor),
      m_createdAt(std::move(createdAt))
{
}

int PurchaseItem::id() const { return m_id; }
int PurchaseItem::purchaseId() const { return m_purchaseId; }
int PurchaseItem::productId() const { return m_productId; }
int PurchaseItem::quantity() const { return m_quantity; }
qlonglong PurchaseItem::unitPurchasePriceMinor() const { return m_unitPurchasePriceMinor; }
int PurchaseItem::taxRateBasisPoints() const { return m_taxRateBasisPoints; }
qlonglong PurchaseItem::discountMinor() const { return m_discountMinor; }
qlonglong PurchaseItem::lineTotalMinor() const { return m_lineTotalMinor; }
const QString& PurchaseItem::createdAt() const { return m_createdAt; }

} // namespace smartstock
