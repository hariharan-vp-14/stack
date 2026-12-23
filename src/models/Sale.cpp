#include "smartstock/models/Sale.h"

#include <utility>

namespace smartstock {

Sale::Sale(
    int id,
    QString referenceNumber,
    int customerId,
    int createdBy,
    QString saleDate,
    QString status,
    qlonglong subtotalMinor,
    qlonglong discountMinor,
    qlonglong taxMinor,
    qlonglong totalMinor,
    QString notes,
    QString createdAt,
    QString updatedAt)
    : m_id(id),
      m_referenceNumber(std::move(referenceNumber)),
      m_customerId(customerId),
      m_createdBy(createdBy),
      m_saleDate(std::move(saleDate)),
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

int Sale::id() const { return m_id; }
const QString& Sale::referenceNumber() const { return m_referenceNumber; }
int Sale::customerId() const { return m_customerId; }
int Sale::createdBy() const { return m_createdBy; }
const QString& Sale::saleDate() const { return m_saleDate; }
const QString& Sale::status() const { return m_status; }
qlonglong Sale::subtotalMinor() const { return m_subtotalMinor; }
qlonglong Sale::discountMinor() const { return m_discountMinor; }
qlonglong Sale::taxMinor() const { return m_taxMinor; }
qlonglong Sale::totalMinor() const { return m_totalMinor; }
const QString& Sale::notes() const { return m_notes; }
const QString& Sale::createdAt() const { return m_createdAt; }
const QString& Sale::updatedAt() const { return m_updatedAt; }

} // namespace smartstock
