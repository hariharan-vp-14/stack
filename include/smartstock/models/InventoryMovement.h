#pragma once

#include <QString>

namespace smartstock {

class InventoryMovement
{
public:
    InventoryMovement() = default;
    InventoryMovement(
        int id,
        int productId,
        QString movementType,
        QString direction,
        int quantity,
        int quantityChange,
        int quantityBefore,
        int quantityAfter,
        QString sourceType,
        int sourceId,
        int sourceItemId,
        QString sourceKey,
        QString movementDate,
        int createdBy,
        QString reason,
        QString notes,
        QString createdAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int productId() const;
    [[nodiscard]] const QString& movementType() const;
    [[nodiscard]] const QString& direction() const;
    [[nodiscard]] int quantity() const;
    [[nodiscard]] int quantityChange() const;
    [[nodiscard]] int quantityBefore() const;
    [[nodiscard]] int quantityAfter() const;
    [[nodiscard]] const QString& sourceType() const;
    [[nodiscard]] int sourceId() const;
    [[nodiscard]] int sourceItemId() const;
    [[nodiscard]] const QString& sourceKey() const;
    [[nodiscard]] const QString& movementDate() const;
    [[nodiscard]] int createdBy() const;
    [[nodiscard]] const QString& reason() const;
    [[nodiscard]] const QString& notes() const;
    [[nodiscard]] const QString& createdAt() const;

private:
    int m_id = 0;
    int m_productId = 0;
    QString m_movementType;
    QString m_direction;
    int m_quantity = 0;
    int m_quantityChange = 0;
    int m_quantityBefore = 0;
    int m_quantityAfter = 0;
    QString m_sourceType;
    int m_sourceId = 0;
    int m_sourceItemId = 0;
    QString m_sourceKey;
    QString m_movementDate;
    int m_createdBy = 0;
    QString m_reason;
    QString m_notes;
    QString m_createdAt;
};

} // namespace smartstock
