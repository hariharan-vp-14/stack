#include "smartstock/services/PartyService.h"

#include "smartstock/repositories/SupplierRepository.h"
#include "smartstock/repositories/CustomerRepository.h"
#include "smartstock/services/AuthorizationService.h"

#include <utility>

namespace smartstock {

PartyService::PartyService(
    AuthorizationService& authorization,
    QString connectionName)
    : m_authorization(authorization),
      m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> PartyService::createSupplier(
    const QString& name,
    const QString& contactPerson,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }
    return SupplierRepository(m_connectionName).createSupplier(
        name,
        contactPerson,
        email,
        phone,
        address,
        taxRegistrationNumber,
        notes,
        isActive);
}

RepositoryResult<void> PartyService::updateSupplier(
    int id,
    const QString& name,
    const QString& contactPerson,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    return SupplierRepository(m_connectionName).updateSupplier(
        id,
        name,
        contactPerson,
        email,
        phone,
        address,
        taxRegistrationNumber,
        notes,
        isActive);
}

RepositoryResult<int> PartyService::createCustomer(
    const QString& name,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<int>::failureResult(
            authorization.error);
    }
    return CustomerRepository(m_connectionName).createCustomer(
        name,
        email,
        phone,
        address,
        taxRegistrationNumber,
        notes,
        isActive);
}

RepositoryResult<void> PartyService::updateCustomer(
    int id,
    const QString& name,
    const QString& email,
    const QString& phone,
    const QString& address,
    const QString& taxRegistrationNumber,
    const QString& notes,
    bool isActive)
{
    const auto authorization =
        m_authorization.requireAdministrator();
    if (!authorization.success) {
        return RepositoryResult<void>::failureResult(
            authorization.error);
    }
    return CustomerRepository(m_connectionName).updateCustomer(
        id,
        name,
        email,
        phone,
        address,
        taxRegistrationNumber,
        notes,
        isActive);
}

} // namespace smartstock
