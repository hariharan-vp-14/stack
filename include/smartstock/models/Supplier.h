#pragma once

#include <QString>

namespace smartstock {

class Supplier
{
public:
    Supplier() = default;
    Supplier(
        int id,
        QString name,
        QString contactPerson,
        QString email,
        QString phone,
        QString address,
        QString taxRegistrationNumber,
        QString notes,
        bool isActive,
        QString createdAt,
        QString updatedAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] const QString& name() const;
    [[nodiscard]] const QString& contactPerson() const;
    [[nodiscard]] const QString& email() const;
    [[nodiscard]] const QString& phone() const;
    [[nodiscard]] const QString& address() const;
    [[nodiscard]] const QString& taxRegistrationNumber() const;
    [[nodiscard]] const QString& notes() const;
    [[nodiscard]] bool isActive() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

    void setId(int id);
    void setName(QString name);
    void setContactPerson(QString contactPerson);
    void setEmail(QString email);
    void setPhone(QString phone);
    void setAddress(QString address);
    void setTaxRegistrationNumber(QString taxRegistrationNumber);
    void setNotes(QString notes);
    void setIsActive(bool isActive);
    void setCreatedAt(QString createdAt);
    void setUpdatedAt(QString updatedAt);

private:
    int m_id = 0;
    QString m_name;
    QString m_contactPerson;
    QString m_email;
    QString m_phone;
    QString m_address;
    QString m_taxRegistrationNumber;
    QString m_notes;
    bool m_isActive = true;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
