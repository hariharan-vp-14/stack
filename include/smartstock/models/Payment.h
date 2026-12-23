#pragma once

#include <QString>

namespace smartstock {

class Payment
{
public:
    Payment() = default;
    Payment(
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
        QString updatedAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int saleId() const;
    [[nodiscard]] int purchaseId() const;
    [[nodiscard]] const QString& referenceNumber() const;
    [[nodiscard]] qlonglong amountMinor() const;
    [[nodiscard]] const QString& paymentMethod() const;
    [[nodiscard]] const QString& status() const;
    [[nodiscard]] const QString& paymentDate() const;
    [[nodiscard]] const QString& transactionReference() const;
    [[nodiscard]] const QString& notes() const;
    [[nodiscard]] int createdBy() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

private:
    int m_id = 0;
    int m_saleId = 0;
    int m_purchaseId = 0;
    QString m_referenceNumber;
    qlonglong m_amountMinor = 0;
    QString m_paymentMethod;
    QString m_status;
    QString m_paymentDate;
    QString m_transactionReference;
    QString m_notes;
    int m_createdBy = 0;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
