#include "smartstock/models/Payment.h"

#include <utility>

namespace smartstock {

Payment::Payment(
    int id,
    int saleId,
    int purchaseId,
    QString referenceNumber,
    qlonglong amountMinor,
    QString paymentMethod,
    QString status,
    QString paymentDate,
    QString transactionReference,
    QString notes,
    int createdBy,
    QString createdAt,
    QString updatedAt)
    : m_id(id),
      m_saleId(saleId),
      m_purchaseId(purchaseId),
      m_referenceNumber(std::move(referenceNumber)),
      m_amountMinor(amountMinor),
      m_paymentMethod(std::move(paymentMethod)),
      m_status(std::move(status)),
      m_paymentDate(std::move(paymentDate)),
      m_transactionReference(std::move(transactionReference)),
      m_notes(std::move(notes)),
      m_createdBy(createdBy),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

int Payment::id() const { return m_id; }
int Payment::saleId() const { return m_saleId; }
int Payment::purchaseId() const { return m_purchaseId; }
const QString& Payment::referenceNumber() const { return m_referenceNumber; }
qlonglong Payment::amountMinor() const { return m_amountMinor; }
const QString& Payment::paymentMethod() const { return m_paymentMethod; }
const QString& Payment::status() const { return m_status; }
const QString& Payment::paymentDate() const { return m_paymentDate; }
const QString& Payment::transactionReference() const { return m_transactionReference; }
const QString& Payment::notes() const { return m_notes; }
int Payment::createdBy() const { return m_createdBy; }
const QString& Payment::createdAt() const { return m_createdAt; }
const QString& Payment::updatedAt() const { return m_updatedAt; }

} // namespace smartstock
