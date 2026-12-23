#include "smartstock/models/Product.h"

#include <utility>

namespace smartstock {

Product::Product(
    int id,
    QString sku,
    QString barcode,
    QString name,
    QString description,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int stockQuantity,
    int lowStockThreshold,
    bool isActive,
    QString createdAt,
    QString updatedAt)
    : m_id(id),
      m_sku(std::move(sku)),
      m_barcode(std::move(barcode)),
      m_name(std::move(name)),
      m_description(std::move(description)),
      m_categoryId(categoryId),
      m_purchasePriceMinor(purchasePriceMinor),
      m_sellingPriceMinor(sellingPriceMinor),
      m_stockQuantity(stockQuantity),
      m_lowStockThreshold(lowStockThreshold),
      m_isActive(isActive),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

int Product::id() const { return m_id; }
const QString& Product::sku() const { return m_sku; }
const QString& Product::barcode() const { return m_barcode; }
const QString& Product::name() const { return m_name; }
const QString& Product::description() const { return m_description; }
int Product::categoryId() const { return m_categoryId; }
qlonglong Product::purchasePriceMinor() const { return m_purchasePriceMinor; }
qlonglong Product::sellingPriceMinor() const { return m_sellingPriceMinor; }
int Product::stockQuantity() const { return m_stockQuantity; }
int Product::lowStockThreshold() const { return m_lowStockThreshold; }
bool Product::isActive() const { return m_isActive; }
const QString& Product::createdAt() const { return m_createdAt; }
const QString& Product::updatedAt() const { return m_updatedAt; }

void Product::setId(int id) { m_id = id; }
void Product::setSku(QString sku) { m_sku = std::move(sku); }
void Product::setBarcode(QString barcode) { m_barcode = std::move(barcode); }
void Product::setName(QString name) { m_name = std::move(name); }
void Product::setDescription(QString description) { m_description = std::move(description); }
void Product::setCategoryId(int categoryId) { m_categoryId = categoryId; }
void Product::setPurchasePriceMinor(qlonglong purchasePriceMinor) { m_purchasePriceMinor = purchasePriceMinor; }
void Product::setSellingPriceMinor(qlonglong sellingPriceMinor) { m_sellingPriceMinor = sellingPriceMinor; }
void Product::setStockQuantity(int stockQuantity) { m_stockQuantity = stockQuantity; }
void Product::setLowStockThreshold(int lowStockThreshold) { m_lowStockThreshold = lowStockThreshold; }
void Product::setIsActive(bool isActive) { m_isActive = isActive; }
void Product::setCreatedAt(QString createdAt) { m_createdAt = std::move(createdAt); }
void Product::setUpdatedAt(QString updatedAt) { m_updatedAt = std::move(updatedAt); }

} // namespace smartstock
