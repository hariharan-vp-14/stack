#pragma once

#include <QString>

namespace smartstock {

class Product
{
public:
    Product() = default;
    Product(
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
        QString updatedAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] const QString& sku() const;
    [[nodiscard]] const QString& barcode() const;
    [[nodiscard]] const QString& name() const;
    [[nodiscard]] const QString& description() const;
    [[nodiscard]] int categoryId() const;
    [[nodiscard]] qlonglong purchasePriceMinor() const;
    [[nodiscard]] qlonglong sellingPriceMinor() const;
    [[nodiscard]] int stockQuantity() const;
    [[nodiscard]] int lowStockThreshold() const;
    [[nodiscard]] bool isActive() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

    void setId(int id);
    void setSku(QString sku);
    void setBarcode(QString barcode);
    void setName(QString name);
    void setDescription(QString description);
    void setCategoryId(int categoryId);
    void setPurchasePriceMinor(qlonglong purchasePriceMinor);
    void setSellingPriceMinor(qlonglong sellingPriceMinor);
    void setStockQuantity(int stockQuantity);
    void setLowStockThreshold(int lowStockThreshold);
    void setIsActive(bool isActive);
    void setCreatedAt(QString createdAt);
    void setUpdatedAt(QString updatedAt);

private:
    int m_id = 0;
    QString m_sku;
    QString m_barcode;
    QString m_name;
    QString m_description;
    int m_categoryId = 0;
    qlonglong m_purchasePriceMinor = 0;
    qlonglong m_sellingPriceMinor = 0;
    int m_stockQuantity = 0;
    int m_lowStockThreshold = 0;
    bool m_isActive = true;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
