#pragma once

#include <QString>

namespace smartstock {

class Purchase
{
public:
    Purchase() = default;
    Purchase(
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
        QString updatedAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] int supplierId() const;
    [[nodiscard]] const QString& referenceNumber() const;
    [[nodiscard]] int createdBy() const;
    [[nodiscard]] const QString& purchaseDate() const;
    [[nodiscard]] const QString& status() const;
    [[nodiscard]] qlonglong subtotalMinor() const;
    [[nodiscard]] qlonglong discountMinor() const;
    [[nodiscard]] qlonglong taxMinor() const;
    [[nodiscard]] qlonglong totalMinor() const;
    [[nodiscard]] const QString& notes() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

private:
    int m_id = 0;
    int m_supplierId = 0;
    QString m_referenceNumber;
    int m_createdBy = 0;
    QString m_purchaseDate;
    QString m_status = QStringLiteral("DRAFT");
    qlonglong m_subtotalMinor = 0;
    qlonglong m_discountMinor = 0;
    qlonglong m_taxMinor = 0;
    qlonglong m_totalMinor = 0;
    QString m_notes;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
