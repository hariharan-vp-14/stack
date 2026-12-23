#include "smartstock/models/SaleItem.h"

#include <utility>

namespace smartstock {

SaleItem::SaleItem(
    int id,
    int saleId,
    int productId,
    int quantity,
    qlonglong unitSellingPriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor,
    qlonglong lineTotalMinor,
    QString createdAt)
    : m_id(id),
      m_saleId(saleId),
      m_productId(productId),
      m_quantity(quantity),
      m_unitSellingPriceMinor(unitSellingPriceMinor),
      m_taxRateBasisPoints(taxRateBasisPoints),
      m_discountMinor(discountMinor),
      m_lineTotalMinor(lineTotalMinor),
      m_createdAt(std::move(createdAt))
{
}

int SaleItem::id() const { return m_id; }
int SaleItem::saleId() const { return m_saleId; }
int SaleItem::productId() const { return m_productId; }
int SaleItem::quantity() const { return m_quantity; }
qlonglong SaleItem::unitSellingPriceMinor() const { return m_unitSellingPriceMinor; }
int SaleItem::taxRateBasisPoints() const { return m_taxRateBasisPoints; }
qlonglong SaleItem::discountMinor() const { return m_discountMinor; }
qlonglong SaleItem::lineTotalMinor() const { return m_lineTotalMinor; }
const QString& SaleItem::createdAt() const { return m_createdAt; }

} // namespace smartstock
