#include "smartstock/models/Purchase.h"

#include <utility>

namespace smartstock {

Purchase::Purchase(
    int id,
    int supplierId,
    QString referenceNumber,
    int createdBy,
    QString purchaseDate,
    QString status,
    qlonglong subtotalMinor,
    qlonglong discountMinor,
    qlonglong taxMinor,
    qlonglong totalMinor,
    QString notes,
    QString createdAt,
    QString updatedAt)
    : m_id(id),
      m_supplierId(supplierId),
      m_referenceNumber(std::move(referenceNumber)),
      m_createdBy(createdBy),
      m_purchaseDate(std::move(purchaseDate)),
      m_status(std::move(status)),
      m_subtotalMinor(subtotalMinor),
      m_discountMinor(discountMinor),
      m_taxMinor(taxMinor),
      m_totalMinor(totalMinor),
      m_notes(std::move(notes)),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

int Purchase::id() const { return m_id; }
int Purchase::supplierId() const { return m_supplierId; }
const QString& Purchase::referenceNumber() const { return m_referenceNumber; }
int Purchase::createdBy() const { return m_createdBy; }
const QString& Purchase::purchaseDate() const { return m_purchaseDate; }
const QString& Purchase::status() const { return m_status; }
qlonglong Purchase::subtotalMinor() const { return m_subtotalMinor; }
qlonglong Purchase::discountMinor() const { return m_discountMinor; }
qlonglong Purchase::taxMinor() const { return m_taxMinor; }
qlonglong Purchase::totalMinor() const { return m_totalMinor; }
const QString& Purchase::notes() const { return m_notes; }
const QString& Purchase::createdAt() const { return m_createdAt; }
const QString& Purchase::updatedAt() const { return m_updatedAt; }

} // namespace smartstock
