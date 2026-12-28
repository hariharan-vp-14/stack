#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/SalesRepository.h"

#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <limits>
#include <utility>

namespace smartstock {

SalesRepository::SalesRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> SalesRepository::createSale(
    const QString& referenceNumber,
    int customerId,
    int createdBy,
    const QString& saleDate,
    const QString& status,
    qlonglong subtotalMinor,
    qlonglong taxMinor,
    qlonglong discountMinor,
    qlonglong totalMinor,
    const QString& notes)
{
    if (referenceNumber.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale reference number is required."));
    }
    if (createdBy <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Created-by user ID must be greater than zero."));
    }
    if (saleDate.trimmed().isEmpty()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale date is required."));
    }
    QString statusError;
    if (!validateStatus(status, statusError)) {
        return RepositoryResult<int>::failureResult(statusError);
    }
    if (subtotalMinor < 0 || taxMinor < 0 ||
        discountMinor < 0 || totalMinor < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale monetary values cannot be negative."));
    }
    if (discountMinor > subtotalMinor ||
        totalMinor != subtotalMinor - discountMinor + taxMinor) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral(
                "Sale total must equal subtotal minus discount plus tax."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    if (customerId != 0) {
        RepositoryResult<bool> customer = customerExists(customerId);
        if (!customer.success) {
            return RepositoryResult<int>::failureResult(customer.error);
        }
        if (!customer.value) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced customer does not exist."));
        }
    }
    RepositoryResult<bool> user = userExists(createdBy);
    if (!user.success) return RepositoryResult<int>::failureResult(user.error);
    if (!user.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("The referenced user does not exist."));

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to start sale transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO sales("
        "reference_number, customer_id, created_by, sale_date, status, "
        "subtotal_minor, tax_minor, discount_minor, total_minor, notes"
        ") VALUES("
        ":reference_number, :customer_id, :created_by, :sale_date, :status, "
        ":subtotal_minor, :tax_minor, :discount_minor, :total_minor, :notes"
        ");"));
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(
        QStringLiteral(":customer_id"),
        customerId == 0 ? QVariant() : QVariant(customerId));
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    query.bindValue(QStringLiteral(":sale_date"), saleDate.trimmed());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":subtotal_minor"), subtotalMinor);
    query.bindValue(QStringLiteral(":tax_minor"), taxMinor);
    query.bindValue(QStringLiteral(":discount_minor"), discountMinor);
    query.bindValue(QStringLiteral(":total_minor"), totalMinor);
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        QString operationError =
            QStringLiteral("Failed to create sale: %1").arg(databaseError);
        if (databaseError.contains(
                QStringLiteral("UNIQUE"),
                Qt::CaseInsensitive)) {
            operationError =
                QStringLiteral(
                    "A sale with that reference number already exists.");
        }
        const QString rollbackError =
            rollbackFailure(database,
                operationError);
        return RepositoryResult<int>::failureResult(rollbackError);
    }
    if (!releaseRepositorySavepoint(database)) {
        const QString rollbackError =
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale transaction."));
        return RepositoryResult<int>::failureResult(rollbackError);
    }
    return RepositoryResult<int>::successResult(query.lastInsertId().toInt());
}

RepositoryResult<Sale> SalesRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Sale>::failureResult(
            QStringLiteral("Sale ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Sale>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, reference_number, customer_id, created_by, sale_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM sales WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Sale>::failureResult(
            QStringLiteral("Failed to retrieve sale: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Sale>::failureResult(
            QStringLiteral("Sale was not found."));
    }
    return RepositoryResult<Sale>::successResult(saleFromQuery(query));
}

RepositoryResult<std::vector<Sale>> SalesRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, reference_number, customer_id, created_by, sale_date, "
            "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
            "notes, created_at, updated_at "
            "FROM sales ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Failed to retrieve sales: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Sale> sales;
    while (query.next()) sales.push_back(saleFromQuery(query));
    return RepositoryResult<std::vector<Sale>>::successResult(std::move(sales));
}

RepositoryResult<std::vector<Sale>> SalesRepository::findByCustomerId(
    int customerId) const
{
    if (customerId <= 0) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Customer ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, reference_number, customer_id, created_by, sale_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM sales WHERE customer_id=:customer_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":customer_id"), customerId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Failed to retrieve sales: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Sale> sales;
    while (query.next()) sales.push_back(saleFromQuery(query));
    return RepositoryResult<std::vector<Sale>>::successResult(std::move(sales));
}

RepositoryResult<std::vector<Sale>> SalesRepository::findByStatus(
    const QString& status) const
{
    QString error;
    if (!validateStatus(status, error)) {
        return RepositoryResult<std::vector<Sale>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, reference_number, customer_id, created_by, sale_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM sales WHERE status=:status ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Sale>>::failureResult(
            QStringLiteral("Failed to retrieve sales: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Sale> sales;
    while (query.next()) sales.push_back(saleFromQuery(query));
    return RepositoryResult<std::vector<Sale>>::successResult(std::move(sales));
}

RepositoryResult<std::vector<SaleItem>>
SalesRepository::findItemsBySaleId(int saleId) const
{
    if (saleId <= 0) {
        return RepositoryResult<std::vector<SaleItem>>::failureResult(
            QStringLiteral("Sale ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<SaleItem>>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sale_id, product_id, quantity, "
        "unit_selling_price_minor, tax_rate_basis_points, "
        "discount_minor, line_total_minor, created_at "
        "FROM sale_items WHERE sale_id=:sale_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":sale_id"), saleId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<SaleItem>>::failureResult(
            QStringLiteral("Failed to retrieve sale items: %1")
                .arg(query.lastError().text()));
    }
    std::vector<SaleItem> items;
    while (query.next()) items.push_back(saleItemFromQuery(query));
    return RepositoryResult<std::vector<SaleItem>>::successResult(std::move(items));
}

RepositoryResult<void> SalesRepository::updateSale(
    int id,
    const QString& referenceNumber,
    int customerId,
    const QString& saleDate,
    const QString& status,
    qlonglong subtotalMinor,
    qlonglong taxMinor,
    qlonglong discountMinor,
    qlonglong totalMinor,
    const QString& notes)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale ID must be greater than zero."));
    }
    if (referenceNumber.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale reference number is required."));
    }
    if (saleDate.trimmed().isEmpty()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale date is required."));
    }
    QString statusError;
    if (!validateStatus(status, statusError)) {
        return RepositoryResult<void>::failureResult(statusError);
    }
    if (subtotalMinor < 0 || taxMinor < 0 ||
        discountMinor < 0 || totalMinor < 0 ||
        discountMinor > subtotalMinor ||
        totalMinor != subtotalMinor - discountMinor + taxMinor) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral(
                "Sale monetary values or total are invalid."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    if (customerId != 0) {
        RepositoryResult<bool> customer = customerExists(customerId);
        if (!customer.success) return RepositoryResult<void>::failureResult(customer.error);
        if (!customer.value) return RepositoryResult<void>::failureResult(
            QStringLiteral("The referenced customer does not exist."));
    }
    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start sale update transaction."));
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE sales SET reference_number=:reference_number, "
        "customer_id=:customer_id, sale_date=:sale_date, status=:status, "
        "subtotal_minor=:subtotal_minor, tax_minor=:tax_minor, "
        "discount_minor=:discount_minor, total_minor=:total_minor, "
        "notes=:notes, updated_at=:updated_at WHERE id=:id;"));
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(
        QStringLiteral(":customer_id"),
        customerId == 0 ? QVariant() : QVariant(customerId));
    query.bindValue(QStringLiteral(":sale_date"), saleDate.trimmed());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":subtotal_minor"), subtotalMinor);
    query.bindValue(QStringLiteral(":tax_minor"), taxMinor);
    query.bindValue(QStringLiteral(":discount_minor"), discountMinor);
    query.bindValue(QStringLiteral(":total_minor"), totalMinor);
    query.bindValue(
        QStringLiteral(":notes"),
        notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        const QString operationError =
            databaseError.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)
                ? QStringLiteral("A sale with that reference number already exists.")
                : QStringLiteral("Failed to update sale: %1").arg(databaseError);
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database, operationError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Sale was not found.")));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale update transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<int> SalesRepository::addSaleItem(
    int saleId,
    int productId,
    int quantity,
    qlonglong unitSellingPriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor)
{
    if (saleId <= 0 || productId <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale and product IDs must be greater than zero."));
    }
    if (quantity <= 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale item quantity must be greater than zero."));
    }
    if (unitSellingPriceMinor < 0) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Unit selling price cannot be negative."));
    }
    if (taxRateBasisPoints < 0 || taxRateBasisPoints > 10000) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Tax rate must be between 0 and 10000 basis points."));
    }
    if (discountMinor < 0 ||
        unitSellingPriceMinor >
            std::numeric_limits<qlonglong>::max() / quantity ||
        discountMinor >
            static_cast<qlonglong>(quantity) * unitSellingPriceMinor) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale item discount or monetary value is invalid."));
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    RepositoryResult<bool> product = productExists(productId);
    if (!product.success) return RepositoryResult<int>::failureResult(product.error);
    if (!product.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("The referenced product does not exist."));
    RepositoryResult<bool> sale = saleExists(saleId);
    if (!sale.success) return RepositoryResult<int>::failureResult(sale.error);
    if (!sale.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("Sale was not found."));

    QSqlQuery header(database);
    header.prepare(QStringLiteral(
        "SELECT status, tax_minor, discount_minor "
        "FROM sales WHERE id=:id LIMIT 1;"));
    header.bindValue(QStringLiteral(":id"), saleId);
    if (!header.exec() || !header.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to retrieve sale status."));
    }
    if (header.value(0).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Items can only be added to DRAFT sales."));
    }
    const qlonglong taxMinor = header.value(1).toLongLong();
    const qlonglong saleDiscountMinor = header.value(2).toLongLong();
    const qlonglong lineTotal =
        static_cast<qlonglong>(quantity) * unitSellingPriceMinor -
        discountMinor;

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to start sale item transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO sale_items("
        "sale_id, product_id, quantity, unit_selling_price_minor, "
        "tax_rate_basis_points, discount_minor, line_total_minor"
        ") VALUES("
        ":sale_id, :product_id, :quantity, :unit_price, "
        ":tax_rate, :discount, :line_total"
        ");"));
    query.bindValue(QStringLiteral(":sale_id"), saleId);
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":quantity"), quantity);
    query.bindValue(QStringLiteral(":unit_price"), unitSellingPriceMinor);
    query.bindValue(QStringLiteral(":tax_rate"), taxRateBasisPoints);
    query.bindValue(QStringLiteral(":discount"), discountMinor);
    query.bindValue(QStringLiteral(":line_total"), lineTotal);
    if (!query.exec()) {
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to add sale item: %1")
                    .arg(query.lastError().text())));
    }
    RepositoryResult<void> totals =
        recalculateSaleTotals(database, saleId,
            taxMinor, saleDiscountMinor);
    if (!totals.success) {
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database, totals.error));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale item transaction.")));
    }
    return RepositoryResult<int>::successResult(query.lastInsertId().toInt());
}

RepositoryResult<void> SalesRepository::updateSaleItem(
    int itemId,
    int productId,
    int quantity,
    qlonglong unitSellingPriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor)
{
    if (itemId <= 0 || productId <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale item and product IDs must be greater than zero."));
    }
    if (quantity <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale item quantity must be greater than zero."));
    }
    if (unitSellingPriceMinor < 0 ||
        taxRateBasisPoints < 0 || taxRateBasisPoints > 10000 ||
        discountMinor < 0 ||
        unitSellingPriceMinor >
            std::numeric_limits<qlonglong>::max() / quantity ||
        discountMinor >
            static_cast<qlonglong>(quantity) * unitSellingPriceMinor) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale item price, discount, or tax is invalid."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    RepositoryResult<int> saleId = findDraftSaleIdByItem(itemId);
    if (!saleId.success) {
        return RepositoryResult<void>::failureResult(saleId.error);
    }
    RepositoryResult<bool> product = productExists(productId);
    if (!product.success) return RepositoryResult<void>::failureResult(product.error);
    if (!product.value) return RepositoryResult<void>::failureResult(
        QStringLiteral("The referenced product does not exist."));

    QSqlQuery header(database);
    header.prepare(QStringLiteral(
        "SELECT tax_minor, discount_minor FROM sales WHERE id=:id;"));
    header.bindValue(QStringLiteral(":id"), saleId.value);
    if (!header.exec() || !header.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to retrieve sale totals."));
    }
    const qlonglong taxMinor = header.value(0).toLongLong();
    const qlonglong saleDiscountMinor = header.value(1).toLongLong();
    const qlonglong lineTotal =
        static_cast<qlonglong>(quantity) * unitSellingPriceMinor -
        discountMinor;

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start sale item update transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE sale_items SET product_id=:product_id, quantity=:quantity, "
        "unit_selling_price_minor=:unit_price, "
        "tax_rate_basis_points=:tax_rate, discount_minor=:discount, "
        "line_total_minor=:line_total WHERE id=:id;"));
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":quantity"), quantity);
    query.bindValue(QStringLiteral(":unit_price"), unitSellingPriceMinor);
    query.bindValue(QStringLiteral(":tax_rate"), taxRateBasisPoints);
    query.bindValue(QStringLiteral(":discount"), discountMinor);
    query.bindValue(QStringLiteral(":line_total"), lineTotal);
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to update sale item: %1")
                    .arg(query.lastError().text())));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Sale item was not found.")));
    }
    RepositoryResult<void> totals =
        recalculateSaleTotals(database, saleId.value,
            taxMinor, saleDiscountMinor);
    if (!totals.success) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database, totals.error));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale item update transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SalesRepository::removeSaleItem(int itemId)
{
    if (itemId <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale item ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    RepositoryResult<int> saleId = findDraftSaleIdByItem(itemId);
    if (!saleId.success) {
        return RepositoryResult<void>::failureResult(saleId.error);
    }
    QSqlQuery header(database);
    header.prepare(QStringLiteral(
        "SELECT tax_minor, discount_minor FROM sales WHERE id=:id;"));
    header.bindValue(QStringLiteral(":id"), saleId.value);
    if (!header.exec() || !header.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to retrieve sale totals."));
    }
    const qlonglong taxMinor = header.value(0).toLongLong();
    const qlonglong saleDiscountMinor = header.value(1).toLongLong();

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start sale item removal transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "DELETE FROM sale_items WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to remove sale item: %1")
                    .arg(query.lastError().text())));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Sale item was not found.")));
    }
    RepositoryResult<void> totals =
        recalculateSaleTotals(database, saleId.value,
            taxMinor, saleDiscountMinor);
    if (!totals.success) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database, totals.error));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale item removal transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SalesRepository::deleteSale(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery statusQuery(database);
    statusQuery.prepare(QStringLiteral(
        "SELECT status FROM sales WHERE id=:id LIMIT 1;"));
    statusQuery.bindValue(QStringLiteral(":id"), id);
    if (!statusQuery.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to retrieve sale status."));
    }
    if (!statusQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale was not found."));
    }
    if (statusQuery.value(0).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Only DRAFT sales can be deleted."));
    }
    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to start sale deletion transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM sales WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to delete sale: %1")
                    .arg(query.lastError().text())));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Sale was not found.")));
    }
    if (!releaseRepositorySavepoint(database)) {
        return RepositoryResult<void>::failureResult(
            rollbackFailure(database,
                QStringLiteral("Failed to commit sale deletion transaction.")));
    }
    return RepositoryResult<void>::successResult();
}

bool SalesRepository::validateStatus(
    const QString& status,
    QString& error) const
{
    const QString normalized = status.trimmed().toUpper();
    if (normalized != QStringLiteral("DRAFT") &&
        normalized != QStringLiteral("COMPLETED") &&
        normalized != QStringLiteral("CANCELLED")) {
        error = QStringLiteral(
            "Sale status must be DRAFT, COMPLETED, or CANCELLED.");
        return false;
    }
    return true;
}

QString SalesRepository::rollbackFailure(
    QSqlDatabase& database,
    const QString& operationError) const
{
    QString rollbackError;
    if (!rollbackRepositorySavepoint(database, rollbackError)) {
        return QStringLiteral("%1 Rollback failed: %2")
            .arg(operationError, rollbackError);
    }
    return operationError;
}

RepositoryResult<bool> SalesRepository::saleExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM sales WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate sale: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> SalesRepository::customerExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM customers WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate customer: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> SalesRepository::userExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM users WHERE id=:id AND is_active=1 LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate user: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> SalesRepository::productExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate product: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<int> SalesRepository::findDraftSaleIdByItem(
    int itemId) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sales repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT si.sale_id, s.status "
        "FROM sale_items si "
        "JOIN sales s ON s.id=si.sale_id "
        "WHERE si.id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to retrieve sale item."));
    }
    if (!query.next()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale item was not found."));
    }
    if (query.value(1).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Sale items can only be changed on DRAFT sales."));
    }
    return RepositoryResult<int>::successResult(query.value(0).toInt());
}

RepositoryResult<void> SalesRepository::recalculateSaleTotals(
    QSqlDatabase& database,
    int saleId,
    qlonglong taxMinor,
    qlonglong discountMinor)
{
    QSqlQuery sumQuery(database);
    sumQuery.prepare(QStringLiteral(
        "SELECT COALESCE(SUM(line_total_minor),0) "
        "FROM sale_items WHERE sale_id=:id;"));
    sumQuery.bindValue(QStringLiteral(":id"), saleId);
    if (!sumQuery.exec() || !sumQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to recalculate sale totals."));
    }
    const qlonglong subtotalMinor = sumQuery.value(0).toLongLong();
    if (discountMinor > subtotalMinor) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Sale discount cannot exceed subtotal."));
    }
    const qlonglong totalMinor =
        subtotalMinor - discountMinor + taxMinor;
    if (totalMinor < 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Calculated sale total cannot be negative."));
    }
    QSqlQuery update(database);
    update.prepare(QStringLiteral(
        "UPDATE sales SET subtotal_minor=:subtotal, "
        "discount_minor=:discount, tax_minor=:tax, total_minor=:total, "
        "updated_at=:updated_at WHERE id=:id;"));
    update.bindValue(QStringLiteral(":subtotal"), subtotalMinor);
    update.bindValue(QStringLiteral(":discount"), discountMinor);
    update.bindValue(QStringLiteral(":tax"), taxMinor);
    update.bindValue(QStringLiteral(":total"), totalMinor);
    update.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    update.bindValue(QStringLiteral(":id"), saleId);
    if (!update.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update sale totals: %1")
                .arg(update.lastError().text()));
    }
    return RepositoryResult<void>::successResult();
}

Sale SalesRepository::saleFromQuery(const QSqlQuery& query) const
{
    return Sale(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).isNull() ? 0 : query.value(2).toInt(),
        query.value(3).toInt(),
        query.value(4).toString(),
        query.value(5).toString(),
        query.value(6).toLongLong(),
        query.value(7).toLongLong(),
        query.value(8).toLongLong(),
        query.value(9).toLongLong(),
        query.value(10).isNull() ? QString() : query.value(10).toString(),
        query.value(11).toString(),
        query.value(12).toString());
}

SaleItem SalesRepository::saleItemFromQuery(const QSqlQuery& query) const
{
    return SaleItem(
        query.value(0).toInt(),
        query.value(1).toInt(),
        query.value(2).toInt(),
        query.value(3).toInt(),
        query.value(4).toLongLong(),
        query.value(5).toInt(),
        query.value(6).toLongLong(),
        query.value(7).toLongLong(),
        query.value(8).toString());
}

} // namespace smartstock
