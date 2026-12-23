#include "smartstock/repositories/ProductRepository.h"

#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

ProductRepository::ProductRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> ProductRepository::createProduct(
    const QString& sku,
    const QString& barcode,
    const QString& name,
    const QString& description,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int initialStockQuantity,
    int lowStockThreshold,
    bool isActive)
{
    QString error;
    if (!validateCreateData(
            sku,
            name,
            categoryId,
            purchasePriceMinor,
            sellingPriceMinor,
            initialStockQuantity,
            lowStockThreshold,
            error)) {
        return RepositoryResult<int>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }

    RepositoryResult<bool> categoryCheck = categoryExists(categoryId);
    if (!categoryCheck.success) {
        return RepositoryResult<int>::failureResult(categoryCheck.error);
    }
    if (!categoryCheck.value) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("The referenced category does not exist."));
    }

    RepositoryResult<bool> skuCheck = skuExists(sku);
    if (!skuCheck.success) {
        return RepositoryResult<int>::failureResult(skuCheck.error);
    }
    if (skuCheck.value) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("A product with that SKU already exists."));
    }

    if (!barcode.trimmed().isEmpty()) {
        QSqlQuery barcodeQuery(database);
        barcodeQuery.prepare(QStringLiteral(
            "SELECT 1 FROM products WHERE barcode=:barcode LIMIT 1;"));
        barcodeQuery.bindValue(QStringLiteral(":barcode"), barcode.trimmed());
        if (!barcodeQuery.exec()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("Failed to check product barcode: %1")
                    .arg(barcodeQuery.lastError().text()));
        }
        if (barcodeQuery.next()) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("A product with that barcode already exists."));
        }
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO products("
        "sku, barcode, name, description, category_id, "
        "purchase_price_minor, selling_price_minor, stock_quantity, "
        "low_stock_threshold, is_active"
        ") VALUES("
        ":sku, :barcode, :name, :description, :category_id, "
        ":purchase_price_minor, :selling_price_minor, :stock_quantity, "
        ":low_stock_threshold, :is_active"
        ");"));
    query.bindValue(QStringLiteral(":sku"), sku.trimmed());
    query.bindValue(
        QStringLiteral(":barcode"),
        barcode.trimmed().isEmpty() ? QVariant() : barcode.trimmed());
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed().isEmpty() ? QVariant() : description.trimmed());
    query.bindValue(QStringLiteral(":category_id"), categoryId);
    query.bindValue(QStringLiteral(":purchase_price_minor"), purchasePriceMinor);
    query.bindValue(QStringLiteral(":selling_price_minor"), sellingPriceMinor);
    query.bindValue(QStringLiteral(":stock_quantity"), initialStockQuantity);
    query.bindValue(QStringLiteral(":low_stock_threshold"), lowStockThreshold);
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
            if (databaseError.contains(QStringLiteral("barcode"), Qt::CaseInsensitive)) {
                return RepositoryResult<int>::failureResult(
                    QStringLiteral("A product with that barcode already exists."));
            }
            return RepositoryResult<int>::failureResult(
                QStringLiteral("A product with that SKU already exists."));
        }
        if (databaseError.contains(QStringLiteral("FOREIGN KEY"), Qt::CaseInsensitive)) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("The referenced category does not exist."));
        }
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create product: %1")
                .arg(databaseError));
    }
    return RepositoryResult<int>::successResult(query.lastInsertId().toInt());
}

RepositoryResult<Product> ProductRepository::findById(int id) const
{
    if (id <= 0) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sku, barcode, name, description, category_id, "
        "purchase_price_minor, selling_price_minor, stock_quantity, "
        "low_stock_threshold, is_active, created_at, updated_at "
        "FROM products WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Failed to retrieve product: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Product was not found."));
    }
    return RepositoryResult<Product>::successResult(productFromQuery(query));
}

RepositoryResult<Product> ProductRepository::findBySku(
    const QString& sku) const
{
    QString error;
    if (!validateRequiredText(sku, QStringLiteral("SKU"), error)) {
        return RepositoryResult<Product>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sku, barcode, name, description, category_id, "
        "purchase_price_minor, selling_price_minor, stock_quantity, "
        "low_stock_threshold, is_active, created_at, updated_at "
        "FROM products WHERE sku=:sku LIMIT 1;"));
    query.bindValue(QStringLiteral(":sku"), sku.trimmed());
    if (!query.exec()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Failed to retrieve product: %1")
                .arg(query.lastError().text()));
    }
    if (!query.next()) {
        return RepositoryResult<Product>::failureResult(
            QStringLiteral("Product was not found."));
    }
    return RepositoryResult<Product>::successResult(productFromQuery(query));
}

RepositoryResult<std::vector<Product>> ProductRepository::findByName(
    const QString& name) const
{
    QString error;
    if (!validateRequiredText(name, QStringLiteral("Product name"), error)) {
        return RepositoryResult<std::vector<Product>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sku, barcode, name, description, category_id, "
        "purchase_price_minor, selling_price_minor, stock_quantity, "
        "low_stock_threshold, is_active, created_at, updated_at "
        "FROM products WHERE name=:name ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    if (!query.exec()) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Failed to retrieve products: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Product> products;
    while (query.next()) {
        products.push_back(productFromQuery(query));
    }
    return RepositoryResult<std::vector<Product>>::successResult(
        std::move(products));
}

RepositoryResult<std::vector<Product>> ProductRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, sku, barcode, name, description, category_id, "
            "purchase_price_minor, selling_price_minor, stock_quantity, "
            "low_stock_threshold, is_active, created_at, updated_at "
            "FROM products ORDER BY name ASC, id ASC;"))) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Failed to retrieve products: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Product> products;
    while (query.next()) {
        products.push_back(productFromQuery(query));
    }
    return RepositoryResult<std::vector<Product>>::successResult(
        std::move(products));
}

RepositoryResult<std::vector<Product>> ProductRepository::findByCategoryId(
    int categoryId) const
{
    if (categoryId <= 0) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, sku, barcode, name, description, category_id, "
        "purchase_price_minor, selling_price_minor, stock_quantity, "
        "low_stock_threshold, is_active, created_at, updated_at "
        "FROM products WHERE category_id=:category_id "
        "ORDER BY name ASC, id ASC;"));
    query.bindValue(QStringLiteral(":category_id"), categoryId);
    if (!query.exec()) {
        return RepositoryResult<std::vector<Product>>::failureResult(
            QStringLiteral("Failed to retrieve products: %1")
                .arg(query.lastError().text()));
    }
    std::vector<Product> products;
    while (query.next()) {
        products.push_back(productFromQuery(query));
    }
    return RepositoryResult<std::vector<Product>>::successResult(
        std::move(products));
}

RepositoryResult<void> ProductRepository::updateProduct(
    int id,
    const QString& sku,
    const QString& barcode,
    const QString& name,
    const QString& description,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int lowStockThreshold,
    bool isActive)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QString error;
    if (!validateCreateData(
            sku,
            name,
            categoryId,
            purchasePriceMinor,
            sellingPriceMinor,
            0,
            lowStockThreshold,
            error)) {
        return RepositoryResult<void>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }

    RepositoryResult<Product> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }

    RepositoryResult<bool> categoryCheck = categoryExists(categoryId);
    if (!categoryCheck.success) {
        return RepositoryResult<void>::failureResult(categoryCheck.error);
    }
    if (!categoryCheck.value) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("The referenced category does not exist."));
    }

    QSqlQuery skuQuery(database);
    skuQuery.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE sku=:sku AND id<>:id LIMIT 1;"));
    skuQuery.bindValue(QStringLiteral(":sku"), sku.trimmed());
    skuQuery.bindValue(QStringLiteral(":id"), id);
    if (!skuQuery.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to check product SKU: %1")
                .arg(skuQuery.lastError().text()));
    }
    if (skuQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("A product with that SKU already exists."));
    }

    if (!barcode.trimmed().isEmpty()) {
        QSqlQuery barcodeQuery(database);
        barcodeQuery.prepare(QStringLiteral(
            "SELECT 1 FROM products "
            "WHERE barcode=:barcode AND id<>:id LIMIT 1;"));
        barcodeQuery.bindValue(QStringLiteral(":barcode"), barcode.trimmed());
        barcodeQuery.bindValue(QStringLiteral(":id"), id);
        if (!barcodeQuery.exec()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Failed to check product barcode: %1")
                    .arg(barcodeQuery.lastError().text()));
        }
        if (barcodeQuery.next()) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A product with that barcode already exists."));
        }
    }

    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE products SET "
        "sku=:sku, barcode=:barcode, name=:name, description=:description, "
        "category_id=:category_id, "
        "purchase_price_minor=:purchase_price_minor, "
        "selling_price_minor=:selling_price_minor, "
        "low_stock_threshold=:low_stock_threshold, "
        "is_active=:is_active, updated_at=:updated_at "
        "WHERE id=:id;"));
    query.bindValue(QStringLiteral(":sku"), sku.trimmed());
    query.bindValue(
        QStringLiteral(":barcode"),
        barcode.trimmed().isEmpty() ? QVariant() : barcode.trimmed());
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(
        QStringLiteral(":description"),
        description.trimmed().isEmpty() ? QVariant() : description.trimmed());
    query.bindValue(QStringLiteral(":category_id"), categoryId);
    query.bindValue(QStringLiteral(":purchase_price_minor"), purchasePriceMinor);
    query.bindValue(QStringLiteral(":selling_price_minor"), sellingPriceMinor);
    query.bindValue(QStringLiteral(":low_stock_threshold"), lowStockThreshold);
    query.bindValue(QStringLiteral(":is_active"), isActive ? 1 : 0);
    query.bindValue(
        QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
            if (databaseError.contains(QStringLiteral("barcode"), Qt::CaseInsensitive)) {
                return RepositoryResult<void>::failureResult(
                    QStringLiteral("A product with that barcode already exists."));
            }
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A product with that SKU already exists."));
        }
        if (databaseError.contains(QStringLiteral("FOREIGN KEY"), Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("The referenced category does not exist."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update product: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> ProductRepository::deleteProduct(int id)
{
    if (id <= 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    RepositoryResult<Product> existing = findById(id);
    if (!existing.success) {
        return RepositoryResult<void>::failureResult(existing.error);
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM products WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(QStringLiteral("FOREIGN KEY"), Qt::CaseInsensitive) ||
            databaseError.contains(QStringLiteral("constraint failed"), Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Product cannot be deleted because it is referenced by inventory or transaction records."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete product: %1")
                .arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Product was not found."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<bool> ProductRepository::exists(int id) const
{
    if (id <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check product: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> ProductRepository::skuExists(
    const QString& sku) const
{
    QString error;
    if (!validateRequiredText(sku, QStringLiteral("SKU"), error)) {
        return RepositoryResult<bool>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE sku=:sku LIMIT 1;"));
    query.bindValue(QStringLiteral(":sku"), sku.trimmed());
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check product SKU: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> ProductRepository::nameExists(
    const QString& name) const
{
    QString error;
    if (!validateRequiredText(name, QStringLiteral("Product name"), error)) {
        return RepositoryResult<bool>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE name=:name LIMIT 1;"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to check product name: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

bool ProductRepository::validateRequiredText(
    const QString& value,
    const QString& fieldName,
    QString& error) const
{
    if (value.trimmed().isEmpty()) {
        error = QStringLiteral("%1 is required.").arg(fieldName);
        return false;
    }
    return true;
}

bool ProductRepository::validateCreateData(
    const QString& sku,
    const QString& name,
    int categoryId,
    qlonglong purchasePriceMinor,
    qlonglong sellingPriceMinor,
    int initialStockQuantity,
    int lowStockThreshold,
    QString& error) const
{
    if (!validateRequiredText(sku, QStringLiteral("SKU"), error)) {
        return false;
    }
    if (!validateRequiredText(name, QStringLiteral("Product name"), error)) {
        return false;
    }
    if (categoryId <= 0) {
        error = QStringLiteral("Category ID must be greater than zero.");
        return false;
    }
    if (purchasePriceMinor < 0) {
        error = QStringLiteral("Purchase price cannot be negative.");
        return false;
    }
    if (sellingPriceMinor < 0) {
        error = QStringLiteral("Selling price cannot be negative.");
        return false;
    }
    if (initialStockQuantity < 0) {
        error = QStringLiteral("Initial stock quantity cannot be negative.");
        return false;
    }
    if (lowStockThreshold < 0) {
        error = QStringLiteral("Low-stock threshold cannot be negative.");
        return false;
    }
    return true;
}

RepositoryResult<bool> ProductRepository::categoryExists(
    int categoryId) const
{
    if (categoryId <= 0) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Category ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Product repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM categories WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), categoryId);
    if (!query.exec()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Failed to validate category: %1")
                .arg(query.lastError().text()));
    }
    return RepositoryResult<bool>::successResult(query.next());
}

Product ProductRepository::productFromQuery(
    const QSqlQuery& query) const
{
    return Product(
        query.value(0).toInt(),
        query.value(1).toString(),
        query.value(2).isNull() ? QString() : query.value(2).toString(),
        query.value(3).toString(),
        query.value(4).isNull() ? QString() : query.value(4).toString(),
        query.value(5).toInt(),
        query.value(6).toLongLong(),
        query.value(7).toLongLong(),
        query.value(8).toInt(),
        query.value(9).toInt(),
        query.value(10).toInt() == 1,
        query.value(11).toString(),
        query.value(12).toString());
}

} // namespace smartstock
