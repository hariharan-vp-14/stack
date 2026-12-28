#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/PurchaseRepository.h"

#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <limits>
#include <utility>

namespace smartstock {

PurchaseRepository::PurchaseRepository(QString connectionName)
    : m_connectionName(std::move(connectionName))
{
}

RepositoryResult<int> PurchaseRepository::createPurchase(
    int supplierId,
    const QString& referenceNumber,
    int createdBy,
    const QString& purchaseDate,
    const QString& status,
    qlonglong subtotalMinor,
    qlonglong taxMinor,
    qlonglong discountMinor,
    qlonglong totalMinor,
    const QString& notes)
{
    QString error;
    if (!validatePurchaseData(
            supplierId, referenceNumber, createdBy, purchaseDate,
            status, subtotalMinor, taxMinor, discountMinor,
            totalMinor, error)) {
        return RepositoryResult<int>::failureResult(error);
    }

    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    RepositoryResult<bool> supplier = supplierExists(supplierId);
    if (!supplier.success) return RepositoryResult<int>::failureResult(supplier.error);
    if (!supplier.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("The referenced supplier does not exist."));
    RepositoryResult<bool> user = userExists(createdBy);
    if (!user.success) return RepositoryResult<int>::failureResult(user.error);
    if (!user.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("The referenced user does not exist."));

    if (!beginRepositorySavepoint(database)) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to start purchase transaction."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO purchases("
        "supplier_id, reference_number, created_by, purchase_date, status, "
        "subtotal_minor, tax_minor, discount_minor, total_minor, notes"
        ") VALUES("
        ":supplier_id, :reference_number, :created_by, :purchase_date, :status, "
        ":subtotal_minor, :tax_minor, :discount_minor, :total_minor, :notes"
        ");"));
    query.bindValue(QStringLiteral(":supplier_id"), supplierId);
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    query.bindValue(QStringLiteral(":purchase_date"), purchaseDate.trimmed());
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
        database.rollback();
        if (databaseError.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
            return RepositoryResult<int>::failureResult(
                QStringLiteral("A purchase with that reference number already exists."));
        }
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to create purchase: %1").arg(databaseError));
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to commit purchase transaction."));
    }
    return RepositoryResult<int>::successResult(
        query.lastInsertId().toInt());
}

RepositoryResult<Purchase> PurchaseRepository::findById(int id) const
{
    if (id <= 0) return RepositoryResult<Purchase>::failureResult(
        QStringLiteral("Purchase ID must be greater than zero."));
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<Purchase>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, supplier_id, reference_number, created_by, purchase_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM purchases WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) return RepositoryResult<Purchase>::failureResult(
        QStringLiteral("Failed to retrieve purchase: %1").arg(query.lastError().text()));
    if (!query.next()) return RepositoryResult<Purchase>::failureResult(
        QStringLiteral("Purchase was not found."));
    return RepositoryResult<Purchase>::successResult(purchaseFromQuery(query));
}

RepositoryResult<std::vector<Purchase>> PurchaseRepository::findAll() const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Purchase>>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    if (!query.exec(QStringLiteral(
            "SELECT id, supplier_id, reference_number, created_by, purchase_date, "
            "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
            "notes, created_at, updated_at "
            "FROM purchases ORDER BY id ASC;"))) {
        return RepositoryResult<std::vector<Purchase>>::failureResult(
            QStringLiteral("Failed to retrieve purchases: %1").arg(query.lastError().text()));
    }
    std::vector<Purchase> purchases;
    while (query.next()) purchases.push_back(purchaseFromQuery(query));
    return RepositoryResult<std::vector<Purchase>>::successResult(std::move(purchases));
}

RepositoryResult<std::vector<Purchase>> PurchaseRepository::findBySupplierId(
    int supplierId) const
{
    if (supplierId <= 0) return RepositoryResult<std::vector<Purchase>>::failureResult(
        QStringLiteral("Supplier ID must be greater than zero."));
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Purchase>>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, supplier_id, reference_number, created_by, purchase_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM purchases WHERE supplier_id=:supplier_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":supplier_id"), supplierId);
    if (!query.exec()) return RepositoryResult<std::vector<Purchase>>::failureResult(
        QStringLiteral("Failed to retrieve purchases: %1").arg(query.lastError().text()));
    std::vector<Purchase> purchases;
    while (query.next()) purchases.push_back(purchaseFromQuery(query));
    return RepositoryResult<std::vector<Purchase>>::successResult(std::move(purchases));
}

RepositoryResult<std::vector<Purchase>> PurchaseRepository::findByStatus(
    const QString& status) const
{
    QString error;
    if (!validateStatus(status, error)) {
        return RepositoryResult<std::vector<Purchase>>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<Purchase>>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, supplier_id, reference_number, created_by, purchase_date, "
        "status, subtotal_minor, discount_minor, tax_minor, total_minor, "
        "notes, created_at, updated_at "
        "FROM purchases WHERE status=:status ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    if (!query.exec()) return RepositoryResult<std::vector<Purchase>>::failureResult(
        QStringLiteral("Failed to retrieve purchases: %1").arg(query.lastError().text()));
    std::vector<Purchase> purchases;
    while (query.next()) purchases.push_back(purchaseFromQuery(query));
    return RepositoryResult<std::vector<Purchase>>::successResult(std::move(purchases));
}

RepositoryResult<std::vector<PurchaseItem>>
PurchaseRepository::findItemsByPurchaseId(int purchaseId) const
{
    if (purchaseId <= 0) {
        return RepositoryResult<std::vector<PurchaseItem>>::failureResult(
            QStringLiteral("Purchase ID must be greater than zero."));
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<std::vector<PurchaseItem>>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT id, purchase_id, product_id, quantity, "
        "unit_purchase_price_minor, tax_rate_basis_points, "
        "discount_minor, line_total_minor, created_at "
        "FROM purchase_items WHERE purchase_id=:purchase_id ORDER BY id ASC;"));
    query.bindValue(QStringLiteral(":purchase_id"), purchaseId);
    if (!query.exec()) return RepositoryResult<std::vector<PurchaseItem>>::failureResult(
        QStringLiteral("Failed to retrieve purchase items: %1").arg(query.lastError().text()));
    std::vector<PurchaseItem> items;
    while (query.next()) items.push_back(purchaseItemFromQuery(query));
    return RepositoryResult<std::vector<PurchaseItem>>::successResult(std::move(items));
}

RepositoryResult<void> PurchaseRepository::updatePurchase(
    int id,
    int supplierId,
    const QString& referenceNumber,
    const QString& purchaseDate,
    const QString& status,
    qlonglong subtotalMinor,
    qlonglong taxMinor,
    qlonglong discountMinor,
    qlonglong totalMinor,
    const QString& notes)
{
    if (id <= 0) return RepositoryResult<void>::failureResult(
        QStringLiteral("Purchase ID must be greater than zero."));
    QString error;
    if (!validatePurchaseData(
            supplierId, referenceNumber, 1, purchaseDate, status,
            subtotalMinor, taxMinor, discountMinor, totalMinor, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    RepositoryResult<bool> supplier = supplierExists(supplierId);
    if (!supplier.success) return RepositoryResult<void>::failureResult(supplier.error);
    if (!supplier.value) return RepositoryResult<void>::failureResult(
        QStringLiteral("The referenced supplier does not exist."));
    if (!beginRepositorySavepoint(database)) return RepositoryResult<void>::failureResult(
        QStringLiteral("Failed to start purchase update transaction."));
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE purchases SET supplier_id=:supplier_id, "
        "reference_number=:reference_number, purchase_date=:purchase_date, "
        "status=:status, subtotal_minor=:subtotal_minor, tax_minor=:tax_minor, "
        "discount_minor=:discount_minor, total_minor=:total_minor, "
        "notes=:notes, updated_at=:updated_at WHERE id=:id;"));
    query.bindValue(QStringLiteral(":supplier_id"), supplierId);
    query.bindValue(QStringLiteral(":reference_number"), referenceNumber.trimmed());
    query.bindValue(QStringLiteral(":purchase_date"), purchaseDate.trimmed());
    query.bindValue(QStringLiteral(":status"), status.trimmed().toUpper());
    query.bindValue(QStringLiteral(":subtotal_minor"), subtotalMinor);
    query.bindValue(QStringLiteral(":tax_minor"), taxMinor);
    query.bindValue(QStringLiteral(":discount_minor"), discountMinor);
    query.bindValue(QStringLiteral(":total_minor"), totalMinor);
    query.bindValue(QStringLiteral(":notes"), notes.trimmed().isEmpty() ? QVariant() : notes.trimmed());
    query.bindValue(QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        database.rollback();
        if (databaseError.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("A purchase with that reference number already exists."));
        }
        if (databaseError.contains(QStringLiteral("completed purchase"), Qt::CaseInsensitive)) {
            return RepositoryResult<void>::failureResult(
                QStringLiteral("Only DRAFT purchases can be updated."));
        }
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update purchase: %1").arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase was not found."));
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to commit purchase update transaction."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<int> PurchaseRepository::addPurchaseItem(
    int purchaseId,
    int productId,
    int quantity,
    qlonglong unitPurchasePriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor)
{
    QString error;
    if (!validateItemData(
            purchaseId, productId, quantity, unitPurchasePriceMinor,
            taxRateBasisPoints, discountMinor, error)) {
        return RepositoryResult<int>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    RepositoryResult<bool> product = productExists(productId);
    if (!product.success) return RepositoryResult<int>::failureResult(product.error);
    if (!product.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("The referenced product does not exist."));
    RepositoryResult<bool> purchase = purchaseExists(purchaseId);
    if (!purchase.success) return RepositoryResult<int>::failureResult(purchase.error);
    if (!purchase.value) return RepositoryResult<int>::failureResult(
        QStringLiteral("Purchase was not found."));

    QSqlQuery draft(database);
    draft.prepare(QStringLiteral(
        "SELECT status, tax_minor, discount_minor "
        "FROM purchases WHERE id=:id LIMIT 1;"));
    draft.bindValue(QStringLiteral(":id"), purchaseId);
    if (!draft.exec() || !draft.next()) return RepositoryResult<int>::failureResult(
        QStringLiteral("Failed to retrieve purchase status."));
    if (draft.value(0).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Items can only be added to DRAFT purchases."));
    }
    const qlonglong taxMinor = draft.value(1).toLongLong();
    const qlonglong purchaseDiscountMinor = draft.value(2).toLongLong();
    const qlonglong gross =
        static_cast<qlonglong>(quantity) * unitPurchasePriceMinor;
    const qlonglong lineTotal = gross - discountMinor;

    if (!beginRepositorySavepoint(database)) return RepositoryResult<int>::failureResult(
        QStringLiteral("Failed to start purchase item transaction."));
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "INSERT INTO purchase_items("
        "purchase_id, product_id, quantity, unit_purchase_price_minor, "
        "tax_rate_basis_points, discount_minor, line_total_minor"
        ") VALUES("
        ":purchase_id, :product_id, :quantity, :unit_price, "
        ":tax_rate, :discount, :line_total"
        ");"));
    query.bindValue(QStringLiteral(":purchase_id"), purchaseId);
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":quantity"), quantity);
    query.bindValue(QStringLiteral(":unit_price"), unitPurchasePriceMinor);
    query.bindValue(QStringLiteral(":tax_rate"), taxRateBasisPoints);
    query.bindValue(QStringLiteral(":discount"), discountMinor);
    query.bindValue(QStringLiteral(":line_total"), lineTotal);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        database.rollback();
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to add purchase item: %1").arg(databaseError));
    }
    RepositoryResult<void> totals =
        recalculatePurchaseTotals(database, purchaseId,
            taxMinor, purchaseDiscountMinor);
    if (!totals.success) {
        database.rollback();
        return RepositoryResult<int>::failureResult(totals.error);
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Failed to commit purchase item transaction."));
    }
    return RepositoryResult<int>::successResult(query.lastInsertId().toInt());
}

RepositoryResult<void> PurchaseRepository::updatePurchaseItem(
    int itemId,
    int productId,
    int quantity,
    qlonglong unitPurchasePriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor)
{
    if (itemId <= 0) return RepositoryResult<void>::failureResult(
        QStringLiteral("Purchase item ID must be greater than zero."));
    QString error;
    if (!validateItemData(
            1, productId, quantity, unitPurchasePriceMinor,
            taxRateBasisPoints, discountMinor, error)) {
        return RepositoryResult<void>::failureResult(error);
    }
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    RepositoryResult<int> purchaseId = findDraftPurchaseIdByItem(itemId);
    if (!purchaseId.success) return RepositoryResult<void>::failureResult(purchaseId.error);
    RepositoryResult<bool> product = productExists(productId);
    if (!product.success) return RepositoryResult<void>::failureResult(product.error);
    if (!product.value) return RepositoryResult<void>::failureResult(
        QStringLiteral("The referenced product does not exist."));

    QSqlQuery purchaseTax(database);
    purchaseTax.prepare(QStringLiteral(
        "SELECT tax_minor, discount_minor FROM purchases WHERE id=:id;"));
    purchaseTax.bindValue(QStringLiteral(":id"), purchaseId.value);
    if (!purchaseTax.exec() || !purchaseTax.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to retrieve purchase totals."));
    }
    const qlonglong taxMinor = purchaseTax.value(0).toLongLong();
    const qlonglong purchaseDiscountMinor = purchaseTax.value(1).toLongLong();
    const qlonglong gross =
        static_cast<qlonglong>(quantity) * unitPurchasePriceMinor;
    const qlonglong lineTotal = gross - discountMinor;

    if (!beginRepositorySavepoint(database)) return RepositoryResult<void>::failureResult(
        QStringLiteral("Failed to start purchase item update transaction."));
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "UPDATE purchase_items SET product_id=:product_id, quantity=:quantity, "
        "unit_purchase_price_minor=:unit_price, "
        "tax_rate_basis_points=:tax_rate, discount_minor=:discount, "
        "line_total_minor=:line_total WHERE id=:id;"));
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":quantity"), quantity);
    query.bindValue(QStringLiteral(":unit_price"), unitPurchasePriceMinor);
    query.bindValue(QStringLiteral(":tax_rate"), taxRateBasisPoints);
    query.bindValue(QStringLiteral(":discount"), discountMinor);
    query.bindValue(QStringLiteral(":line_total"), lineTotal);
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update purchase item: %1").arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase item was not found."));
    }
    RepositoryResult<void> totals =
        recalculatePurchaseTotals(database, purchaseId.value,
            taxMinor, purchaseDiscountMinor);
    if (!totals.success) {
        database.rollback();
        return totals;
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to commit purchase item update transaction."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> PurchaseRepository::removePurchaseItem(int itemId)
{
    if (itemId <= 0) return RepositoryResult<void>::failureResult(
        QStringLiteral("Purchase item ID must be greater than zero."));
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    RepositoryResult<int> purchaseId = findDraftPurchaseIdByItem(itemId);
    if (!purchaseId.success) return RepositoryResult<void>::failureResult(purchaseId.error);
    QSqlQuery purchaseTax(database);
    purchaseTax.prepare(QStringLiteral(
        "SELECT tax_minor, discount_minor FROM purchases WHERE id=:id;"));
    purchaseTax.bindValue(QStringLiteral(":id"), purchaseId.value);
    if (!purchaseTax.exec() || !purchaseTax.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to retrieve purchase totals."));
    }
    const qlonglong taxMinor = purchaseTax.value(0).toLongLong();
    const qlonglong purchaseDiscountMinor = purchaseTax.value(1).toLongLong();
    if (!beginRepositorySavepoint(database)) return RepositoryResult<void>::failureResult(
        QStringLiteral("Failed to start purchase item removal transaction."));
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "DELETE FROM purchase_items WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to remove purchase item: %1").arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase item was not found."));
    }
    RepositoryResult<void> totals =
        recalculatePurchaseTotals(database, purchaseId.value,
            taxMinor, purchaseDiscountMinor);
    if (!totals.success) {
        database.rollback();
        return totals;
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to commit purchase item removal transaction."));
    }
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> PurchaseRepository::deletePurchase(int id)
{
    if (id <= 0) return RepositoryResult<void>::failureResult(
        QStringLiteral("Purchase ID must be greater than zero."));
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery statusQuery(database);
    statusQuery.prepare(QStringLiteral(
        "SELECT status FROM purchases WHERE id=:id LIMIT 1;"));
    statusQuery.bindValue(QStringLiteral(":id"), id);
    if (!statusQuery.exec()) return RepositoryResult<void>::failureResult(
        QStringLiteral("Failed to retrieve purchase status."));
    if (!statusQuery.next()) return RepositoryResult<void>::failureResult(
        QStringLiteral("Purchase was not found."));
    if (statusQuery.value(0).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Only DRAFT purchases can be deleted."));
    }
    if (!beginRepositorySavepoint(database)) return RepositoryResult<void>::failureResult(
        QStringLiteral("Failed to start purchase deletion transaction."));
    QSqlQuery query(database);
    query.prepare(QStringLiteral("DELETE FROM purchases WHERE id=:id;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to delete purchase: %1").arg(databaseError));
    }
    if (query.numRowsAffected() != 1) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase was not found."));
    }
    if (!releaseRepositorySavepoint(database)) {
        database.rollback();
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to commit purchase deletion transaction."));
    }
    return RepositoryResult<void>::successResult();
}

bool PurchaseRepository::validateStatus(
    const QString& status,
    QString& error) const
{
    const QString normalized = status.trimmed().toUpper();
    if (normalized != QStringLiteral("DRAFT") &&
        normalized != QStringLiteral("ORDERED") &&
        normalized != QStringLiteral("RECEIVED") &&
        normalized != QStringLiteral("CANCELLED")) {
        error = QStringLiteral(
            "Purchase status must be DRAFT, ORDERED, RECEIVED, or CANCELLED.");
        return false;
    }
    return true;
}

bool PurchaseRepository::validatePurchaseData(
    int supplierId,
    const QString& referenceNumber,
    int createdBy,
    const QString& purchaseDate,
    const QString& status,
    qlonglong subtotalMinor,
    qlonglong taxMinor,
    qlonglong discountMinor,
    qlonglong totalMinor,
    QString& error) const
{
    if (supplierId <= 0) {
        error = QStringLiteral("Supplier ID must be greater than zero.");
        return false;
    }
    if (referenceNumber.trimmed().isEmpty()) {
        error = QStringLiteral("Purchase reference number is required.");
        return false;
    }
    if (createdBy <= 0) {
        error = QStringLiteral("Created-by user ID must be greater than zero.");
        return false;
    }
    if (purchaseDate.trimmed().isEmpty()) {
        error = QStringLiteral("Purchase date is required.");
        return false;
    }
    if (!validateStatus(status, error)) return false;
    if (subtotalMinor < 0 || taxMinor < 0 || discountMinor < 0 ||
        totalMinor < 0) {
        error = QStringLiteral("Purchase monetary values cannot be negative.");
        return false;
    }
    if (discountMinor > subtotalMinor) {
        error = QStringLiteral("Purchase discount cannot exceed subtotal.");
        return false;
    }
    if (totalMinor != subtotalMinor - discountMinor + taxMinor) {
        error = QStringLiteral(
            "Purchase total must equal subtotal minus discount plus tax.");
        return false;
    }
    return true;
}

bool PurchaseRepository::validateItemData(
    int purchaseId,
    int productId,
    int quantity,
    qlonglong unitPurchasePriceMinor,
    int taxRateBasisPoints,
    qlonglong discountMinor,
    QString& error) const
{
    if (purchaseId <= 0) {
        error = QStringLiteral("Purchase ID must be greater than zero.");
        return false;
    }
    if (productId <= 0) {
        error = QStringLiteral("Product ID must be greater than zero.");
        return false;
    }
    if (quantity <= 0) {
        error = QStringLiteral("Purchase item quantity must be greater than zero.");
        return false;
    }
    if (unitPurchasePriceMinor < 0) {
        error = QStringLiteral("Unit purchase price cannot be negative.");
        return false;
    }
    if (taxRateBasisPoints < 0 || taxRateBasisPoints > 10000) {
        error = QStringLiteral("Tax rate must be between 0 and 10000 basis points.");
        return false;
    }
    if (discountMinor < 0) {
        error = QStringLiteral("Purchase item discount cannot be negative.");
        return false;
    }
    if (unitPurchasePriceMinor >
        std::numeric_limits<qlonglong>::max() / quantity) {
        error = QStringLiteral("Purchase item monetary value is too large.");
        return false;
    }
    if (discountMinor > static_cast<qlonglong>(quantity) *
                             unitPurchasePriceMinor) {
        error = QStringLiteral(
            "Purchase item discount cannot exceed quantity times unit price.");
        return false;
    }
    return true;
}

RepositoryResult<bool> PurchaseRepository::purchaseExists(int id) const
{
    if (id <= 0) return RepositoryResult<bool>::failureResult(
        QStringLiteral("Purchase ID must be greater than zero."));
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM purchases WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) return RepositoryResult<bool>::failureResult(
        QStringLiteral("Failed to validate purchase: %1").arg(query.lastError().text()));
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> PurchaseRepository::supplierExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM suppliers WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) return RepositoryResult<bool>::failureResult(
        QStringLiteral("Failed to validate supplier: %1").arg(query.lastError().text()));
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> PurchaseRepository::userExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM users WHERE id=:id AND is_active=1 LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) return RepositoryResult<bool>::failureResult(
        QStringLiteral("Failed to validate user: %1").arg(query.lastError().text()));
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<bool> PurchaseRepository::productExists(int id) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<bool>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT 1 FROM products WHERE id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), id);
    if (!query.exec()) return RepositoryResult<bool>::failureResult(
        QStringLiteral("Failed to validate product: %1").arg(query.lastError().text()));
    return RepositoryResult<bool>::successResult(query.next());
}

RepositoryResult<int> PurchaseRepository::findDraftPurchaseIdByItem(
    int itemId) const
{
    QSqlDatabase database =
        QSqlDatabase::database(m_connectionName, false);
    if (!database.isValid() || !database.isOpen()) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Purchase repository database connection is not open."));
    }
    QSqlQuery query(database);
    query.prepare(QStringLiteral(
        "SELECT pi.purchase_id, p.status "
        "FROM purchase_items pi "
        "JOIN purchases p ON p.id=pi.purchase_id "
        "WHERE pi.id=:id LIMIT 1;"));
    query.bindValue(QStringLiteral(":id"), itemId);
    if (!query.exec()) return RepositoryResult<int>::failureResult(
        QStringLiteral("Failed to retrieve purchase item."));
    if (!query.next()) return RepositoryResult<int>::failureResult(
        QStringLiteral("Purchase item was not found."));
    if (query.value(1).toString() != QStringLiteral("DRAFT")) {
        return RepositoryResult<int>::failureResult(
            QStringLiteral("Purchase items can only be changed on DRAFT purchases."));
    }
    return RepositoryResult<int>::successResult(query.value(0).toInt());
}

RepositoryResult<void> PurchaseRepository::recalculatePurchaseTotals(
    QSqlDatabase& database,
    int purchaseId,
    qlonglong taxMinor,
    qlonglong discountMinor)
{
    QSqlQuery sumQuery(database);
    sumQuery.prepare(QStringLiteral(
        "SELECT COALESCE(SUM(line_total_minor), 0) "
        "FROM purchase_items WHERE purchase_id=:id;"));
    sumQuery.bindValue(QStringLiteral(":id"), purchaseId);
    if (!sumQuery.exec() || !sumQuery.next()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to recalculate purchase totals."));
    }
    const qlonglong subtotalMinor = sumQuery.value(0).toLongLong();
    if (discountMinor > subtotalMinor) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Purchase discount cannot exceed subtotal."));
    }
    const qlonglong totalMinor =
        subtotalMinor - discountMinor + taxMinor;
    if (totalMinor < 0) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Calculated purchase total cannot be negative."));
    }
    QSqlQuery update(database);
    update.prepare(QStringLiteral(
        "UPDATE purchases SET subtotal_minor=:subtotal, "
        "discount_minor=:discount, tax_minor=:tax, total_minor=:total, "
        "updated_at=:updated_at WHERE id=:id;"));
    update.bindValue(QStringLiteral(":subtotal"), subtotalMinor);
    update.bindValue(QStringLiteral(":discount"), discountMinor);
    update.bindValue(QStringLiteral(":tax"), taxMinor);
    update.bindValue(QStringLiteral(":total"), totalMinor);
    update.bindValue(QStringLiteral(":updated_at"),
        QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    update.bindValue(QStringLiteral(":id"), purchaseId);
    if (!update.exec()) {
        return RepositoryResult<void>::failureResult(
            QStringLiteral("Failed to update purchase totals: %1")
                .arg(update.lastError().text()));
    }
    return RepositoryResult<void>::successResult();
}

Purchase PurchaseRepository::purchaseFromQuery(
    const QSqlQuery& query) const
{
    return Purchase(
        query.value(0).toInt(),
        query.value(1).toInt(),
        query.value(2).toString(),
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

PurchaseItem PurchaseRepository::purchaseItemFromQuery(
    const QSqlQuery& query) const
{
    return PurchaseItem(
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
