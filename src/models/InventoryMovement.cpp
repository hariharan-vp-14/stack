#include "smartstock/models/InventoryMovement.h"

#include <utility>

namespace smartstock {

InventoryMovement::InventoryMovement(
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
    QString createdAt)
    : m_id(id),
      m_productId(productId),
      m_movementType(std::move(movementType)),
      m_direction(std::move(direction)),
      m_quantity(quantity),
      m_quantityChange(quantityChange),
      m_quantityBefore(quantityBefore),
      m_quantityAfter(quantityAfter),
      m_sourceType(std::move(sourceType)),
      m_sourceId(sourceId),
      m_sourceItemId(sourceItemId),
      m_sourceKey(std::move(sourceKey)),
      m_movementDate(std::move(movementDate)),
      m_createdBy(createdBy),
      m_reason(std::move(reason)),
      m_notes(std::move(notes)),
      m_createdAt(std::move(createdAt))
{
}

int InventoryMovement::id() const { return m_id; }
int InventoryMovement::productId() const { return m_productId; }
const QString& InventoryMovement::movementType() const { return m_movementType; }
const QString& InventoryMovement::direction() const { return m_direction; }
int InventoryMovement::quantity() const { return m_quantity; }
int InventoryMovement::quantityChange() const { return m_quantityChange; }
int InventoryMovement::quantityBefore() const { return m_quantityBefore; }
int InventoryMovement::quantityAfter() const { return m_quantityAfter; }
const QString& InventoryMovement::sourceType() const { return m_sourceType; }
int InventoryMovement::sourceId() const { return m_sourceId; }
int InventoryMovement::sourceItemId() const { return m_sourceItemId; }
const QString& InventoryMovement::sourceKey() const { return m_sourceKey; }
const QString& InventoryMovement::movementDate() const { return m_movementDate; }
int InventoryMovement::createdBy() const { return m_createdBy; }
const QString& InventoryMovement::reason() const { return m_reason; }
const QString& InventoryMovement::notes() const { return m_notes; }
const QString& InventoryMovement::createdAt() const { return m_createdAt; }

} // namespace smartstock
