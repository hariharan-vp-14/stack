#include "smartstock/models/Supplier.h"

#include <utility>

namespace smartstock {

Supplier::Supplier(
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
    QString updatedAt)
    : m_id(id),
      m_name(std::move(name)),
      m_contactPerson(std::move(contactPerson)),
      m_email(std::move(email)),
      m_phone(std::move(phone)),
      m_address(std::move(address)),
      m_taxRegistrationNumber(std::move(taxRegistrationNumber)),
      m_notes(std::move(notes)),
      m_isActive(isActive),
      m_createdAt(std::move(createdAt)),
      m_updatedAt(std::move(updatedAt))
{
}

int Supplier::id() const { return m_id; }
const QString& Supplier::name() const { return m_name; }
const QString& Supplier::contactPerson() const { return m_contactPerson; }
const QString& Supplier::email() const { return m_email; }
const QString& Supplier::phone() const { return m_phone; }
const QString& Supplier::address() const { return m_address; }
const QString& Supplier::taxRegistrationNumber() const { return m_taxRegistrationNumber; }
const QString& Supplier::notes() const { return m_notes; }
bool Supplier::isActive() const { return m_isActive; }
const QString& Supplier::createdAt() const { return m_createdAt; }
const QString& Supplier::updatedAt() const { return m_updatedAt; }

void Supplier::setId(int id) { m_id = id; }
void Supplier::setName(QString name) { m_name = std::move(name); }
void Supplier::setContactPerson(QString contactPerson) { m_contactPerson = std::move(contactPerson); }
void Supplier::setEmail(QString email) { m_email = std::move(email); }
void Supplier::setPhone(QString phone) { m_phone = std::move(phone); }
void Supplier::setAddress(QString address) { m_address = std::move(address); }
void Supplier::setTaxRegistrationNumber(QString taxRegistrationNumber) { m_taxRegistrationNumber = std::move(taxRegistrationNumber); }
void Supplier::setNotes(QString notes) { m_notes = std::move(notes); }
void Supplier::setIsActive(bool isActive) { m_isActive = isActive; }
void Supplier::setCreatedAt(QString createdAt) { m_createdAt = std::move(createdAt); }
void Supplier::setUpdatedAt(QString updatedAt) { m_updatedAt = std::move(updatedAt); }

} // namespace smartstock
