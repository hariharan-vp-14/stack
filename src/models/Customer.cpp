#include "smartstock/models/Customer.h"

#include <utility>

namespace smartstock {

Customer::Customer(
    int id,
    QString name,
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

int Customer::id() const { return m_id; }
const QString& Customer::name() const { return m_name; }
const QString& Customer::email() const { return m_email; }
const QString& Customer::phone() const { return m_phone; }
const QString& Customer::address() const { return m_address; }
const QString& Customer::taxRegistrationNumber() const { return m_taxRegistrationNumber; }
const QString& Customer::notes() const { return m_notes; }
bool Customer::isActive() const { return m_isActive; }
const QString& Customer::createdAt() const { return m_createdAt; }
const QString& Customer::updatedAt() const { return m_updatedAt; }

void Customer::setId(int id) { m_id = id; }
void Customer::setName(QString name) { m_name = std::move(name); }
void Customer::setEmail(QString email) { m_email = std::move(email); }
void Customer::setPhone(QString phone) { m_phone = std::move(phone); }
void Customer::setAddress(QString address) { m_address = std::move(address); }
void Customer::setTaxRegistrationNumber(QString taxRegistrationNumber) { m_taxRegistrationNumber = std::move(taxRegistrationNumber); }
void Customer::setNotes(QString notes) { m_notes = std::move(notes); }
void Customer::setIsActive(bool isActive) { m_isActive = isActive; }
void Customer::setCreatedAt(QString createdAt) { m_createdAt = std::move(createdAt); }
void Customer::setUpdatedAt(QString updatedAt) { m_updatedAt = std::move(updatedAt); }

} // namespace smartstock
