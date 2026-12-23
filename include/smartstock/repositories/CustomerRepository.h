#pragma once

#include "smartstock/models/Customer.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QVariant>
#include <QtSql/QSqlQuery>
#include <vector>

namespace smartstock {

class CustomerRepository
{
public:
    explicit CustomerRepository(
        QString connectionName = QStringLiteral("smartstock"));

    [[nodiscard]] RepositoryResult<int> createCustomer(
        const QString& name,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive = true);
    [[nodiscard]] RepositoryResult<Customer> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Customer>> findByName(
        const QString& name) const;
    [[nodiscard]] RepositoryResult<std::vector<Customer>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Customer>> findByEmail(
        const QString& email) const;
    [[nodiscard]] RepositoryResult<std::vector<Customer>> findByPhone(
        const QString& phone) const;
    [[nodiscard]] RepositoryResult<void> updateCustomer(
        int id,
        const QString& name,
        const QString& email,
        const QString& phone,
        const QString& address,
        const QString& taxRegistrationNumber,
        const QString& notes,
        bool isActive);
    [[nodiscard]] RepositoryResult<void> deleteCustomer(int id);
    [[nodiscard]] RepositoryResult<bool> exists(int id) const;
    [[nodiscard]] RepositoryResult<bool> emailExists(
        const QString& email) const;

private:
    [[nodiscard]] bool validateName(
        const QString& name,
        QString& error) const;
    [[nodiscard]] bool validateOptionalEmail(
        const QString& email,
        QString& error) const;
    [[nodiscard]] QVariant nullableText(
        const QString& value) const;
    [[nodiscard]] Customer customerFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
