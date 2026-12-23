#pragma once

#include <QString>

namespace smartstock {

class Refund
{
public:
    Refund() = default;
    Refund(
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
        QString createdAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int originalPaymentId() const;
    [[nodiscard]] const QString& referenceNumber() const;
    [[nodiscard]] qlonglong amountMinor() const;
    [[nodiscard]] const QString& refundMethod() const;
    [[nodiscard]] const QString& status() const;
    [[nodiscard]] const QString& reason() const;
    [[nodiscard]] const QString& refundDate() const;
    [[nodiscard]] const QString& notes() const;
    [[nodiscard]] int createdBy() const;
    [[nodiscard]] const QString& createdAt() const;

private:
    int m_id = 0;
    int m_originalPaymentId = 0;
    QString m_referenceNumber;
    qlonglong m_amountMinor = 0;
    QString m_refundMethod;
    QString m_status;
    QString m_reason;
    QString m_refundDate;
    QString m_notes;
    int m_createdBy = 0;
    QString m_createdAt;
};

} // namespace smartstock
