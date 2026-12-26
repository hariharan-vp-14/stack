#pragma once

#include "smartstock/repositories/RepositoryResult.h"

#include <QString>

namespace smartstock {

class AuthorizationService;

class PartyService
{
public:
    explicit PartyService(
        AuthorizationService& authorization,
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createSupplier(
        const QString& name,
        const QString& contactPerson,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<void> updateSupplier(
        int id,
        const QString& name,
        const QString& contactPerson,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive);

    [[nodiscard]] RepositoryResult<int> createCustomer(
        const QString& name,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<void> updateCustomer(
        int id,
        const QString& name,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive);

private:
    AuthorizationService& m_authorization;
    QString m_connectionName;
};

} // namespace smartstock
