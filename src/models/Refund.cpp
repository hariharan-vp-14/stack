#include "smartstock/models/Refund.h"

#include <utility>

namespace smartstock {

Refund::Refund(
    int id,
    int originalPaymentId,
    QString referenceNumber,
    qlonglong amountMinor,
    QString refundMethod,
    QString status,
    QString reason,
    QString refundDate,
    QString notes,
    int createdBy,
    QString createdAt)
    : m_id(id),
      m_originalPaymentId(originalPaymentId),
      m_referenceNumber(std::move(referenceNumber)),
      m_amountMinor(amountMinor),
      m_refundMethod(std::move(refundMethod)),
      m_status(std::move(status)),
      m_reason(std::move(reason)),
      m_refundDate(std::move(refundDate)),
      m_notes(std::move(notes)),
      m_createdBy(createdBy),
      m_createdAt(std::move(createdAt))
{
}

int Refund::id() const { return m_id; }
int Refund::originalPaymentId() const { return m_originalPaymentId; }
const QString& Refund::referenceNumber() const { return m_referenceNumber; }
qlonglong Refund::amountMinor() const { return m_amountMinor; }
const QString& Refund::refundMethod() const { return m_refundMethod; }
const QString& Refund::status() const { return m_status; }
const QString& Refund::reason() const { return m_reason; }
const QString& Refund::refundDate() const { return m_refundDate; }
const QString& Refund::notes() const { return m_notes; }
int Refund::createdBy() const { return m_createdBy; }
const QString& Refund::createdAt() const { return m_createdAt; }

} // namespace smartstock
