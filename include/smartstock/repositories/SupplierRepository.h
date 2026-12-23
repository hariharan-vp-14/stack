#pragma once

#include "smartstock/models/Supplier.h"
#include "smartstock/repositories/RepositoryResult.h"

#include <QString>
#include <QtSql/QSqlQuery>
#include <QVariant>
#include <vector>

namespace smartstock {

class SupplierRepository
{
public:
    explicit SupplierRepository(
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
    [[nodiscard]] RepositoryResult<Supplier> findById(int id) const;
    [[nodiscard]] RepositoryResult<std::vector<Supplier>> findByName(
        const QString& name) const;
    [[nodiscard]] RepositoryResult<std::vector<Supplier>> findAll() const;
    [[nodiscard]] RepositoryResult<std::vector<Supplier>> findByEmail(
        const QString& email) const;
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
    [[nodiscard]] RepositoryResult<void> deleteSupplier(int id);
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
    [[nodiscard]] Supplier supplierFromQuery(
        const QSqlQuery& query) const;

    QString m_connectionName;
};

} // namespace smartstock
