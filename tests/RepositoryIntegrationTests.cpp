#include "smartstock/database/DatabaseManager.h"
#include "smartstock/database/MigrationManager.h"
#include "smartstock/database/migrations/RolesAndUsersMigration.h"
#include "smartstock/database/migrations/CategoriesAndProductsMigration.h"
#include "smartstock/database/migrations/SuppliersAndCustomersMigration.h"
#include "smartstock/database/migrations/PurchasesAndPurchaseItemsMigration.h"
#include "smartstock/database/migrations/SalesAndSaleItemsMigration.h"
#include "smartstock/database/migrations/PaymentsAndRefundsMigration.h"
#include "smartstock/database/migrations/SalesAndPurchaseReturnsMigration.h"
#include "smartstock/database/migrations/InvoicesAndCreditNotesMigration.h"
#include "smartstock/database/migrations/InventoryMovementsMigration.h"
#include "smartstock/database/migrations/AuditLogsAndApplicationSettingsMigration.h"
#include "smartstock/database/migrations/InventoryIntegrityMigration.h"
#include "smartstock/database/migrations/ApplicationSettingsValidationMigration.h"
#include "smartstock/database/migrations/CreditQuantityIntegrityMigration.h"
#include "smartstock/database/migrations/CreditQuantityBoundaryMigration.h"
#include "smartstock/database/migrations/CreditNoteLifecycleMigration.h"
#include "smartstock/database/migrations/CreditNoteIntegrityMigration.h"
#include "smartstock/database/migrations/AuditLogReplaceProtectionMigration.h"
#include "smartstock/database/migrations/ApplicationSettingsRecursiveTriggerMigration.h"
#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"
#include "smartstock/repositories/CategoryRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/repositories/SupplierRepository.h"
#include "smartstock/repositories/CustomerRepository.h"
#include "smartstock/services/TradeService.h"
#include "smartstock/services/DocumentService.h"
#include "smartstock/services/ReturnService.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include "smartstock/repositories/CreditNoteRepository.h"
#include "smartstock/repositories/PaymentRepository.h"
#include "smartstock/repositories/RefundRepository.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/SalesReturnRepository.h"
#include "smartstock/repositories/PurchaseReturnRepository.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/repositories/InventoryRepository.h"
#include "smartstock/repositories/AuditLogRepository.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/InventoryService.h"
#include "smartstock/services/CatalogService.h"
#include "smartstock/services/PartyService.h"
#include "smartstock/services/AccountService.h"
#include "smartstock/services/ApplicationSettingsService.h"
#include "smartstock/services/AuditService.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QSqlError>
#include <cstdio>
#include <limits>
#include <memory>
#include <algorithm>
#include <vector>

using namespace smartstock;

namespace {

int passed = 0;
int failed = 0;

void check(bool condition, const QString& label)
{
    if (condition) {
        ++passed;
    } else {
        ++failed;
        std::fprintf(stderr, "FAIL %s\n", qPrintable(label));
    }
}

std::vector<Migration> integrationMigrations()
{
    return {
        RolesAndUsersMigration::migration(),
        CategoriesAndProductsMigration::migration(),
        SuppliersAndCustomersMigration::migration(),
        PurchasesAndPurchaseItemsMigration::migration(),
        SalesAndSaleItemsMigration::migration(),
        PaymentsAndRefundsMigration::migration(),
        SalesAndPurchaseReturnsMigration::migration(),
        InvoicesAndCreditNotesMigration::migration(),
        InventoryMovementsMigration::migration(),
        AuditLogsAndApplicationSettingsMigration::migration(),
        InventoryIntegrityMigration::migration(),
        ApplicationSettingsValidationMigration::migration(),
        CreditQuantityIntegrityMigration::migration(),
        CreditQuantityBoundaryMigration::migration(),
        CreditNoteLifecycleMigration::migration(),
        CreditNoteIntegrityMigration::migration(),
        AuditLogReplaceProtectionMigration::migration(),
        ApplicationSettingsRecursiveTriggerMigration::migration()
    };
}

int scalar(const QString& sql)
{
    QSqlQuery query(
        QSqlDatabase::database(QStringLiteral("smartstock"), false));
    if (!query.exec(sql) || !query.next()) {
        return -1;
    }
    return query.value(0).toInt();
}

bool tableExists(const QString& tableName)
{
    QSqlQuery query(
        QSqlDatabase::database(QStringLiteral("smartstock"), false));
    query.prepare(QStringLiteral(
        "SELECT 1 FROM sqlite_master "
        "WHERE type='table' AND name=:name LIMIT 1;"));
    query.bindValue(QStringLiteral(":name"), tableName);
    return query.exec() && query.next();
}

class RepositoryIntegrationFixture
{
public:
    RepositoryIntegrationFixture()
        : m_tempDirectory(),
          m_database(
              QStringLiteral("smartstock"),
              m_tempDirectory.isValid()
                  ? m_tempDirectory.filePath(QStringLiteral("integration.db"))
                  : QStringLiteral("integration.db"))
    {
    }

    bool initialize()
    {
        if (!m_tempDirectory.isValid()) {
            m_error = QStringLiteral("Unable to create temporary directory.");
            return false;
        }
        if (!m_database.open()) {
            m_error = m_database.lastError();
            return false;
        }

        m_migrations = std::make_unique<MigrationManager>(
            QStringLiteral("smartstock"));
        if (!m_migrations->initialize()) {
            m_error = m_migrations->lastError();
            return false;
        }
        if (!m_migrations->applyMigrations(integrationMigrations())) {
            m_error = m_migrations->lastError();
            return false;
        }
        return true;
    }

    ~RepositoryIntegrationFixture()
    {
        m_migrations.reset();
        m_database.close();
        m_tempDirectory.remove();
    }

    [[nodiscard]] bool isValid() const
    {
        return m_tempDirectory.isValid() &&
               m_database.isOpen();
    }

    [[nodiscard]] QString databasePath() const
    {
        return m_database.databasePath();
    }

    [[nodiscard]] QString error() const
    {
        return m_error;
    }

    [[nodiscard]] QSqlDatabase connection() const
    {
        return QSqlDatabase::database(
            QStringLiteral("smartstock"), false);
    }

    [[nodiscard]] MigrationManager& migrations()
    {
        return *m_migrations;
    }

private:
    QTemporaryDir m_tempDirectory;
    DatabaseManager m_database;
    std::unique_ptr<MigrationManager> m_migrations;
    QString m_error;
};

void verifyCreditNoteLifecycleMigration()
{
    const std::vector<Migration> migrations = integrationMigrations();
    std::vector<Migration> throughVersion14 = migrations;
    throughVersion14.resize(14);
    std::vector<Migration> throughVersion15 = migrations;
    throughVersion15.resize(15);

    QTemporaryDir validDirectory;
    check(validDirectory.isValid(),
          QStringLiteral("migration 15 valid-data temp directory"));
    if (!validDirectory.isValid()) {
        return;
    }

    {
        const QString connectionName =
            QStringLiteral("migration15_valid_data");
        DatabaseManager database(
            connectionName,
            validDirectory.filePath(QStringLiteral("valid.db")));
        MigrationManager manager(connectionName);
        bool ready = database.open() &&
                     manager.initialize() &&
                     manager.applyMigrations(throughVersion14);
        check(ready, QStringLiteral("migration 15 historical fixture to version 14"));
        if (ready) {
            QSqlDatabase connection =
                QSqlDatabase::database(connectionName, false);
            QSqlQuery seed(connection);
            ready = seed.exec(QStringLiteral("PRAGMA foreign_keys=OFF;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoices("
                    "id,invoice_number,sale_id,issue_date,status,subtotal_minor,"
                    "tax_minor,discount_minor,total_minor) VALUES("
                    "5001,'M15-VALID-INV',5001,'2026-01-01','DRAFT',200,0,0,200);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoice_items("
                    "id,invoice_id,product_description,quantity,"
                    "unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "5002,5001,'M15 historical item',2,100,0,0,200);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_notes("
                    "id,credit_note_number,invoice_id,issue_date,status,"
                    "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                    "reason,created_by) VALUES("
                    "5003,'M15-VALID-CN',5001,'2026-01-02','ISSUED',"
                    "100,0,0,100,'Historical valid note',1);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_note_items("
                    "id,credit_note_id,invoice_item_id,product_description,"
                    "quantity,unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "5004,5003,5002,'M15 historical item',1,100,0,0,100);"));
            check(ready,
                  QStringLiteral("seed valid pre-migration credit-note records"));
            if (ready) {
                check(manager.applyMigrations(throughVersion15),
                      QStringLiteral("migration 15 preserves valid historical data"));
                QSqlQuery preserved(connection);
                check(preserved.exec(QStringLiteral(
                          "SELECT cn.id,cn.status,cn.amount_minor,"
                          "cni.id,cni.invoice_item_id,cni.quantity "
                          "FROM credit_notes cn JOIN credit_note_items cni "
                          "ON cni.credit_note_id=cn.id WHERE cn.id=5003;")) &&
                          preserved.next() &&
                          preserved.value(0).toInt() == 5003 &&
                          preserved.value(1).toString() == QStringLiteral("ISSUED") &&
                          preserved.value(2).toInt() == 100 &&
                          preserved.value(3).toInt() == 5004 &&
                          preserved.value(4).toInt() == 5002 &&
                          preserved.value(5).toInt() == 1,
                      QStringLiteral("migration 15 copies historical rows unchanged"));
                check(manager.currentVersion() == 15 &&
                          manager.applyMigrations(throughVersion15) &&
                          manager.currentVersion() == 15,
                      QStringLiteral("migration 15 replay is idempotent"));

                QSqlQuery invalidDraftSeed(connection);
                const bool invalidDraftReady =
                    invalidDraftSeed.exec(QStringLiteral(
                        "INSERT INTO invoices("
                        "id,invoice_number,sale_id,issue_date,status,"
                        "subtotal_minor,tax_minor,discount_minor,total_minor) "
                        "VALUES(5005,'M15-CROSS-INV',5005,'2026-01-01',"
                        "'DRAFT',200,0,0,200);")) &&
                    invalidDraftSeed.exec(QStringLiteral(
                        "INSERT INTO invoice_items("
                        "id,invoice_id,product_description,quantity,"
                        "unit_selling_price_minor,tax_rate_basis_points,"
                        "discount_minor,line_total_minor) VALUES("
                        "5006,5005,'M15 cross item',2,100,0,0,200);")) &&
                    invalidDraftSeed.exec(QStringLiteral(
                        "INSERT INTO credit_notes("
                        "id,credit_note_number,invoice_id,issue_date,status,"
                        "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                        "reason,created_by) VALUES("
                        "5007,'M15-CROSS-DRAFT',5001,'2026-01-02','DRAFT',"
                        "100,0,0,100,'Cross transition check',1);")) &&
                    invalidDraftSeed.exec(QStringLiteral(
                        "DROP TRIGGER trg_credit_note_items_require_draft;")) &&
                    invalidDraftSeed.exec(QStringLiteral(
                        "INSERT INTO credit_note_items("
                        "id,credit_note_id,invoice_item_id,product_description,"
                        "quantity,unit_selling_price_minor,tax_rate_basis_points,"
                        "discount_minor,line_total_minor) VALUES("
                        "5008,5007,5006,'M15 cross item',1,100,0,0,100);"));
                check(invalidDraftReady,
                      QStringLiteral(
                          "seed invalid draft relationship for transition guard"));
                QSqlQuery issueInvalidDraft(connection);
                check(invalidDraftReady &&
                          !issueInvalidDraft.exec(QStringLiteral(
                              "UPDATE credit_notes SET status='ISSUED' "
                              "WHERE id=5007;")),
                      QStringLiteral(
                          "database rejects cross-invoice draft issuance"));
                QSqlQuery invalidDraftState(connection);
                check(invalidDraftState.exec(QStringLiteral(
                          "SELECT status FROM credit_notes WHERE id=5007;")) &&
                          invalidDraftState.next() &&
                          invalidDraftState.value(0).toString() ==
                              QStringLiteral("DRAFT"),
                      QStringLiteral(
                          "invalid transition leaves draft status unchanged"));
            }
        }
    }

    QTemporaryDir invalidDirectory;
    check(invalidDirectory.isValid(),
          QStringLiteral("migration 15 invalid-data temp directory"));
    if (!invalidDirectory.isValid()) {
        return;
    }

    {
        const QString connectionName =
            QStringLiteral("migration15_invalid_data");
        DatabaseManager database(
            connectionName,
            invalidDirectory.filePath(QStringLiteral("invalid.db")));
        MigrationManager manager(connectionName);
        bool ready = database.open() &&
                     manager.initialize() &&
                     manager.applyMigrations(throughVersion14);
        check(ready,
              QStringLiteral("migration 15 invalid fixture to version 14"));
        if (ready) {
            QSqlDatabase connection =
                QSqlDatabase::database(connectionName, false);
            QSqlQuery seed(connection);
            ready = seed.exec(QStringLiteral("PRAGMA foreign_keys=OFF;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_notes("
                    "id,credit_note_number,invoice_id,issue_date,status,"
                    "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                    "reason,created_by) VALUES("
                    "5901,'M15-EMPTY-CN',5999,'2026-01-02','ISSUED',"
                    "0,0,0,0,'Historical empty note',5999);"));
            check(ready,
                  QStringLiteral("seed historical empty issued header"));
            if (ready) {
                check(!manager.applyMigrations(throughVersion15),
                      QStringLiteral("migration 15 rejects empty issued history"));
                check(manager.currentVersion() == 14 &&
                          !manager.isMigrationApplied(15),
                      QStringLiteral(
                          "failed migration 15 is not accepted or recorded"));
                QSqlQuery preserved(connection);
                check(preserved.exec(QStringLiteral(
                          "SELECT id,status FROM credit_notes WHERE id=5901;")) &&
                          preserved.next() &&
                          preserved.value(0).toInt() == 5901 &&
                          preserved.value(1).toString() == QStringLiteral("ISSUED"),
                      QStringLiteral(
                          "failed migration 15 preserves invalid history for manual review"));
                QSqlQuery rolledBackTemp(connection);
                check(rolledBackTemp.exec(QStringLiteral(
                          "SELECT COUNT(*) FROM sqlite_temp_master "
                          "WHERE name IN ('credit_note_lifecycle_guard',"
                          "'credit_notes_m15','credit_note_items_m15');")) &&
                          rolledBackTemp.next() &&
                          rolledBackTemp.value(0).toInt() == 0,
                      QStringLiteral(
                          "failed migration 15 rolls back temporary objects"));
            }
        }
    }
}

void verifyCreditNoteIntegrityMigration()
{
    const std::vector<Migration> migrations = integrationMigrations();
    std::vector<Migration> throughVersion15 = migrations;
    throughVersion15.resize(15);

    QTemporaryDir validDirectory;
    check(validDirectory.isValid(),
          QStringLiteral("migration 16 valid-data temp directory"));
    if (!validDirectory.isValid()) {
        return;
    }

    {
        const QString connectionName =
            QStringLiteral("migration16_valid_data");
        DatabaseManager database(
            connectionName,
            validDirectory.filePath(QStringLiteral("valid.db")));
        MigrationManager manager(connectionName);
        bool ready = database.open() &&
                     manager.initialize() &&
                     manager.applyMigrations(throughVersion15);
        check(ready,
              QStringLiteral("migration 16 valid fixture to version 15"));
        if (ready) {
            QSqlDatabase connection =
                QSqlDatabase::database(connectionName, false);
            QSqlQuery seed(connection);
            ready = seed.exec(QStringLiteral("PRAGMA foreign_keys=OFF;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoices("
                    "id,invoice_number,sale_id,issue_date,status,subtotal_minor,"
                    "tax_minor,discount_minor,total_minor) VALUES("
                    "6101,'M16-VALID-INV',6101,'2026-01-01','DRAFT',2,0,0,2);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoice_items("
                    "id,invoice_id,product_description,quantity,"
                    "unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "6102,6101,'M16 valid item',2,1,0,0,2);")) &&
                seed.exec(QStringLiteral(
                    "UPDATE invoices SET status='ISSUED' WHERE id=6101;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_notes("
                    "id,credit_note_number,invoice_id,issue_date,status,"
                    "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                    "reason,created_by) VALUES("
                    "6103,'M16-VALID-CN',6101,'2026-01-02','DRAFT',"
                    "1,0,0,1,'Valid migration fixture',1);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_note_items("
                    "id,credit_note_id,invoice_item_id,product_description,"
                    "quantity,unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "6104,6103,6102,'M16 valid item',1,1,0,0,1);")) &&
                seed.exec(QStringLiteral(
                    "UPDATE credit_notes SET status='ISSUED' WHERE id=6103;"));
            check(ready,
                  QStringLiteral("seed valid migration 16 historical records: %1")
                      .arg(seed.lastError().text()));
            if (ready) {
                check(manager.applyMigrations(migrations) &&
                          manager.currentVersion() == 18,
                      QStringLiteral("migration 16 preserves valid history"));
                QSqlQuery preserved(connection);
                check(preserved.exec(QStringLiteral(
                          "SELECT cn.status,cni.id,cni.quantity,"
                          "typeof(cni.quantity) "
                          "FROM credit_notes cn JOIN credit_note_items cni "
                          "ON cni.credit_note_id=cn.id WHERE cn.id=6103;")) &&
                          preserved.next() &&
                          preserved.value(0).toString() ==
                              QStringLiteral("ISSUED") &&
                          preserved.value(1).toInt() == 6104 &&
                          preserved.value(2).toInt() == 1 &&
                          preserved.value(3).toString() ==
                              QStringLiteral("integer"),
                      QStringLiteral("migration 16 preserves integer item values"));
                check(manager.applyMigrations(migrations) &&
                          manager.currentVersion() == 18,
                      QStringLiteral("migration 16 replay is idempotent"));

                QSqlQuery boundarySeed(connection);
                const bool boundaryReady =
                    boundarySeed.exec(QStringLiteral(
                        "INSERT INTO invoices("
                        "id,invoice_number,sale_id,issue_date,status,"
                        "subtotal_minor,tax_minor,discount_minor,total_minor) "
                        "VALUES(6110,'M16-BOUNDARY-INV',6110,"
                        "'2026-01-01','DRAFT',0,0,0,0);")) &&
                    boundarySeed.exec(QStringLiteral(
                        "INSERT INTO invoice_items("
                        "id,invoice_id,product_description,quantity,"
                        "unit_selling_price_minor,tax_rate_basis_points,"
                        "discount_minor,line_total_minor) VALUES("
                        "6111,6110,'M16 integer boundary',2147483647,"
                        "0,0,0,0);")) &&
                    boundarySeed.exec(QStringLiteral(
                        "INSERT INTO credit_notes("
                        "id,credit_note_number,invoice_id,issue_date,status,"
                        "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                        "reason,created_by) VALUES("
                        "6112,'M16-BOUNDARY-CN',6110,'2026-01-02','DRAFT',"
                        "0,0,0,0,'Integer boundary fixture',1);"));
                check(boundaryReady,
                      QStringLiteral("seed exact supported integer boundary"));
                if (boundaryReady) {
                    CreditNoteRepository boundaryCredits(connectionName);
                    const auto boundaryItem = boundaryCredits.addCreditNoteItem(
                        6112, 6111, 0, QStringLiteral("M16 integer boundary"),
                        std::numeric_limits<int>::max(), 0, 0, 0);
                    check(boundaryItem.success,
                          QStringLiteral(
                              "credit repository accepts exact INT_MAX quantity"));
                    QSqlQuery boundaryValue(connection);
                    check(boundaryValue.exec(QStringLiteral(
                              "SELECT typeof(quantity),quantity FROM "
                              "credit_note_items WHERE credit_note_id=6112;")) &&
                              boundaryValue.next() &&
                              boundaryValue.value(0).toString() ==
                                  QStringLiteral("integer") &&
                              boundaryValue.value(1).toInt() ==
                                  std::numeric_limits<int>::max(),
                          QStringLiteral(
                              "exact INT_MAX quantity remains an integer"));

                    const auto overflowItem = boundaryCredits.addCreditNoteItem(
                        6112, 6111, 0, QStringLiteral("Overflow attempt"),
                        2, std::numeric_limits<qlonglong>::max(), 0, 0);
                    check(!overflowItem.success &&
                              boundaryCredits.findItemsByCreditNoteId(6112)
                                      .value.size() == 1,
                          QStringLiteral(
                              "credit repository rejects multiplication overflow"));
                    QSqlQuery aboveBoundary(connection);
                    check(!aboveBoundary.exec(QStringLiteral(
                              "INSERT INTO invoice_items("
                              "invoice_id,product_description,quantity,"
                              "unit_selling_price_minor,tax_rate_basis_points,"
                              "discount_minor,line_total_minor) VALUES("
                              "6110,'Above integer boundary',2147483648,"
                              "0,0,0,0);")),
                          QStringLiteral(
                              "invoice database rejects quantity above INT_MAX"));
                }
            }
        }
    }

    QTemporaryDir invalidDirectory;
    check(invalidDirectory.isValid(),
          QStringLiteral("migration 16 invalid-data temp directory"));
    if (!invalidDirectory.isValid()) {
        return;
    }

    {
        const QString connectionName =
            QStringLiteral("migration16_invalid_data");
        DatabaseManager database(
            connectionName,
            invalidDirectory.filePath(QStringLiteral("invalid.db")));
        MigrationManager manager(connectionName);
        bool ready = database.open() &&
                     manager.initialize() &&
                     manager.applyMigrations(throughVersion15);
        check(ready,
              QStringLiteral("migration 16 invalid fixture to version 15"));
        if (ready) {
            QSqlDatabase connection =
                QSqlDatabase::database(connectionName, false);
            QSqlQuery seed(connection);
            ready = seed.exec(QStringLiteral("PRAGMA foreign_keys=OFF;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoices("
                    "id,invoice_number,sale_id,issue_date,status,subtotal_minor,"
                    "tax_minor,discount_minor,total_minor) VALUES("
                    "6201,'M16-INVALID-INV',6201,'2026-01-01','DRAFT',2,0,0,2);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO invoice_items("
                    "id,invoice_id,product_description,quantity,"
                    "unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "6202,6201,'M16 invalid item',2,1,0,0,2);")) &&
                seed.exec(QStringLiteral(
                    "UPDATE invoices SET status='ISSUED' WHERE id=6201;")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_notes("
                    "id,credit_note_number,invoice_id,issue_date,status,"
                    "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                    "reason,created_by) VALUES("
                    "6203,'M16-INVALID-CN',6201,'2026-01-02','DRAFT',"
                    "1,0,0,1,'Invalid migration fixture',1);")) &&
                seed.exec(QStringLiteral(
                    "INSERT INTO credit_note_items("
                    "id,credit_note_id,invoice_item_id,product_description,"
                    "quantity,unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES("
                    "6204,6203,6202,'M16 invalid item',0.5,1,0,0,0);"));
            check(ready,
                  QStringLiteral("seed fractional historical item: %1")
                      .arg(seed.lastError().text()));
            if (ready) {
                check(!manager.applyMigrations(migrations) &&
                          manager.currentVersion() == 15 &&
                          !manager.isMigrationApplied(16),
                      QStringLiteral(
                          "migration 16 rejects invalid history transactionally"));
                QSqlQuery unchanged(connection);
                check(unchanged.exec(QStringLiteral(
                          "SELECT typeof(quantity),quantity FROM "
                          "credit_note_items WHERE id=6204;")) &&
                          unchanged.next() &&
                          unchanged.value(0).toString() ==
                              QStringLiteral("real") &&
                          unchanged.value(1).toDouble() == 0.5,
                      QStringLiteral(
                          "failed migration preserves invalid history unchanged"));
                QSqlQuery schema(connection);
                check(schema.exec(QStringLiteral(
                          "SELECT COUNT(*) FROM sqlite_master "
                          "WHERE type='table' AND name IN "
                          "('credit_note_items','credit_note_items_m16');")) &&
                          schema.next() && schema.value(0).toInt() == 1 &&
                          schema.exec(QStringLiteral(
                              "SELECT 1 FROM sqlite_master "
                              "WHERE type='table' AND name='credit_note_items';")) &&
                          schema.next(),
                      QStringLiteral(
                          "failed migration leaves original table schema intact"));
            }
        }
    }
}

void verifyIndependentCreditIssuance(
    const QString& databasePath,
    int invoiceId,
    int invoiceItemId,
    int customerId,
    int userId,
    int productId,
    const QString& description,
    qlonglong unitPrice)
{
    const QString connectionA = QStringLiteral("credit_issue_connection_a");
    const QString connectionB = QStringLiteral("credit_issue_connection_b");
    DatabaseManager managerA(connectionA, databasePath);
    DatabaseManager managerB(connectionB, databasePath);
    const bool openedA = managerA.open();
    const bool openedB = managerB.open();
    check(openedA && openedB,
          QStringLiteral("independent configured SQLite connections open"));
    if (!openedA || !openedB) {
        managerA.close();
        managerB.close();
        return;
    }

    AuthorizationService authorizationA(connectionA);
    AuthorizationService authorizationB(connectionB);
    const auto actorA = UserRepository(connectionA).findById(userId);
    const auto actorB = UserRepository(connectionB).findById(userId);
    const bool authorizedA = actorA.success &&
        authorizationA.establishSession(actorA.value).success;
    const bool authorizedB = actorB.success &&
        authorizationB.establishSession(actorB.value).success;
    check(authorizedA && authorizedB,
          QStringLiteral("independent connection administrator sessions"));
    if (!authorizedA || !authorizedB) {
        managerA.close();
        managerB.close();
        return;
    }

    CreditNoteRepository creditsA(authorizationA, connectionA);
    CreditNoteRepository creditsB(authorizationB, connectionB);
    const auto draftA = creditsA.createCreditNote(
        QStringLiteral("CN-CONCURRENT-A"),
        invoiceId,
        customerId,
        0,
        0,
        QStringLiteral("2026-12-28"),
        QStringLiteral("DRAFT"),
        unitPrice,
        0,
        0,
        unitPrice,
        QStringLiteral("Independent-connection issuance A"),
        {},
        userId);
    const auto draftB = creditsB.createCreditNote(
        QStringLiteral("CN-CONCURRENT-B"),
        invoiceId,
        customerId,
        0,
        0,
        QStringLiteral("2026-12-28"),
        QStringLiteral("DRAFT"),
        unitPrice,
        0,
        0,
        unitPrice,
        QStringLiteral("Independent-connection issuance B"),
        {},
        userId);
    check(draftA.success && draftB.success,
          QStringLiteral("competing draft headers created"));
    if (!draftA.success || !draftB.success) {
        managerA.close();
        managerB.close();
        return;
    }

    const auto itemA = creditsA.addCreditNoteItem(
        draftA.value, invoiceItemId, productId, description, 1, unitPrice, 0, 0);
    const auto itemB = creditsB.addCreditNoteItem(
        draftB.value, invoiceItemId, productId, description, 1, unitPrice, 0, 0);
    check(itemA.success && itemB.success,
          QStringLiteral("both connections stage the same remaining quantity"));
    if (!itemA.success || !itemB.success) {
        managerA.close();
        managerB.close();
        return;
    }

    QSqlDatabase databaseA = QSqlDatabase::database(connectionA, false);
    QSqlDatabase databaseB = QSqlDatabase::database(connectionB, false);
    check(databaseA.transaction() && databaseB.transaction(),
          QStringLiteral("independent competing transactions begin"));

    QSqlQuery snapshotA(databaseA);
    QSqlQuery snapshotB(databaseB);
    const QString activeQuantityQuery = QStringLiteral(
        "SELECT COALESCE(SUM(cni.quantity),0) "
        "FROM credit_note_items cni "
        "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
        "WHERE cni.invoice_item_id=%1 AND cn.status='ISSUED';")
            .arg(invoiceItemId);
    const bool readA = snapshotA.exec(activeQuantityQuery) &&
                       snapshotA.next() &&
                       snapshotA.value(0).toInt() == 0;
    snapshotA.finish();
    const bool readB = snapshotB.exec(activeQuantityQuery) &&
                       snapshotB.next() &&
                       snapshotB.value(0).toInt() == 0;
    snapshotB.finish();
    check(readA && readB,
          QStringLiteral(
              "both transactions observe zero issued quantity before competition"));

    const auto issueA = creditsA.issueCreditNote(draftA.value);
    const auto auditA = issueA.success
        ? AuditRepository(connectionA).append(
              userId, QStringLiteral("ISSUE"), QStringLiteral("CREDIT_NOTE"),
              draftA.value)
        : RepositoryResult<void>::failureResult(issueA.error);
    const bool committedA = issueA.success && auditA.success && databaseA.commit();
    if (!committedA) {
        databaseA.rollback();
    }
    check(committedA,
          QStringLiteral("first independent issuance and audit commit"));

    const auto staleIssueB = creditsB.issueCreditNote(draftB.value);
    const QString lockError = staleIssueB.error;
    const bool lockSurfaced =
        lockError.contains(QStringLiteral("locked"), Qt::CaseInsensitive) ||
        lockError.contains(QStringLiteral("busy"), Qt::CaseInsensitive);
    check(!staleIssueB.success && lockSurfaced,
          QStringLiteral("stale second connection reports SQLite lock/busy"));
    databaseB.rollback();

    const auto afterLockFailure = creditsB.findById(draftB.value);
    const auto stagedItems = creditsB.findItemsByCreditNoteId(draftB.value);
    check(afterLockFailure.success &&
              afterLockFailure.value.status() == QStringLiteral("DRAFT") &&
              stagedItems.success && stagedItems.value.size() == 1,
          QStringLiteral("busy failure leaves staged draft unchanged"));

    check(databaseB.transaction(),
          QStringLiteral("second connection retry transaction begins"));
    const auto retryIssueB = creditsB.issueCreditNote(draftB.value);
    check(!retryIssueB.success,
          QStringLiteral("retry cannot issue quantity already consumed"));
    databaseB.rollback();

    QSqlQuery committedState(databaseA);
    committedState.prepare(QStringLiteral(
        "SELECT "
        "(SELECT COUNT(*) FROM credit_notes WHERE id=:issued "
        "AND status='ISSUED'),"
        "(SELECT COUNT(*) FROM credit_notes WHERE id=:draft "
        "AND status='DRAFT'),"
        "(SELECT COALESCE(SUM(quantity),0) FROM credit_note_items cni "
        "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
        "WHERE cni.invoice_item_id=:item AND cn.status='ISSUED'),"
        "(SELECT COUNT(*) FROM audit_logs WHERE entity_type='CREDIT_NOTE' "
        "AND entity_id=:issued AND action='ISSUE'),"
        "(SELECT COUNT(*) FROM audit_logs WHERE entity_type='CREDIT_NOTE' "
        "AND entity_id=:draft AND action='ISSUE');"));
    committedState.bindValue(QStringLiteral(":issued"), draftA.value);
    committedState.bindValue(QStringLiteral(":draft"), draftB.value);
    committedState.bindValue(QStringLiteral(":item"), invoiceItemId);
    const bool consistent = committedState.exec() &&
        committedState.next() &&
        committedState.value(0).toInt() == 1 &&
        committedState.value(1).toInt() == 1 &&
        committedState.value(2).toInt() == 1 &&
        committedState.value(3).toInt() == 1 &&
        committedState.value(4).toInt() == 0;
    check(consistent,
          QStringLiteral(
              "concurrent issuance quantity and audit state are consistent"));

}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    QString completedDatabasePath;

    {
        RepositoryIntegrationFixture fixture;
        const bool fixtureReady = fixture.initialize();
        check(fixtureReady,
              QStringLiteral("fixture initialization: %1").arg(fixture.error()));
        if (!fixtureReady) {
            return 1;
        }
        if (!fixture.isValid()) {
            check(false, fixture.error());
            std::fprintf(
                stdout,
                "Checks passed: %d, failed: %d\n",
                passed,
                failed);
            return failed == 0 ? 0 : 1;
        }

        verifyCreditNoteLifecycleMigration();
        verifyCreditNoteIntegrityMigration();

        completedDatabasePath = fixture.databasePath();
        check(QFileInfo(completedDatabasePath).isFile(),
              QStringLiteral("temporary database file creation"));
        check(fixture.connection().isOpen(),
              QStringLiteral("database connection open"));

        QSqlQuery pragma(fixture.connection());
        check(pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON;")),
              QStringLiteral("foreign key pragma execution"));
        check(pragma.exec(QStringLiteral("PRAGMA foreign_keys;")) &&
                  pragma.next() &&
                  pragma.value(0).toInt() == 1,
              QStringLiteral("foreign key enforcement enabled"));
        check(pragma.exec(QStringLiteral("PRAGMA recursive_triggers;")) &&
                  pragma.next() &&
                  pragma.value(0).toInt() == 1,
              QStringLiteral("recursive trigger enforcement enabled"));

        check(fixture.migrations().currentVersion() == 18,
              QStringLiteral("current migration version 18"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations")) == 18,
              QStringLiteral("all 18 migrations recorded"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations "
                  "WHERE version=12 "
                  "AND name='harden_application_settings_integer_validation'")) == 1,
              QStringLiteral("migration 12 name and version"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations "
                  "WHERE version=13 "
                  "AND name='harden_credit_note_quantity_integrity'")) == 1,
              QStringLiteral("migration 13 name and version"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations "
                  "WHERE version=14 "
                  "AND name='harden_credit_quantity_relationships'")) == 1,
              QStringLiteral("migration 14 name and version"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations "
                  "WHERE version=15 "
                  "AND name='introduce_credit_note_draft_lifecycle'")) == 1,
              QStringLiteral("migration 15 name and version"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations "
                  "WHERE version=16 "
                  "AND name='harden_credit_note_quantity_and_lifecycle'")) == 1,
              QStringLiteral("migration 16 name and version"));

        check(tableExists(QStringLiteral("roles")),
              QStringLiteral("roles table available"));
        check(tableExists(QStringLiteral("users")),
              QStringLiteral("users table available"));
        check(tableExists(QStringLiteral("products")),
              QStringLiteral("products table available"));
        check(tableExists(QStringLiteral("purchases")),
              QStringLiteral("purchases table available"));
        check(tableExists(QStringLiteral("sales")),
              QStringLiteral("sales table available"));
        check(tableExists(QStringLiteral("payments")),
              QStringLiteral("payments table available"));
        check(tableExists(QStringLiteral("refunds")),
              QStringLiteral("refunds table available"));
        check(tableExists(QStringLiteral("sales_returns")),
              QStringLiteral("sales_returns table available"));
        check(tableExists(QStringLiteral("purchase_returns")),
              QStringLiteral("purchase_returns table available"));
        check(tableExists(QStringLiteral("invoices")),
              QStringLiteral("invoices table available"));
        check(tableExists(QStringLiteral("credit_notes")),
              QStringLiteral("credit_notes table available"));
        check(tableExists(QStringLiteral("inventory_movements")),
              QStringLiteral("inventory_movements table available"));
        check(tableExists(QStringLiteral("audit_logs")),
              QStringLiteral("audit_logs table available"));
        check(tableExists(QStringLiteral("application_settings")),
              QStringLiteral("application_settings table available"));

        QSqlQuery insertSetting(fixture.connection());
        check(insertSetting.exec(QStringLiteral(
                  "INSERT INTO application_settings("
                  "key, value, value_type, description"
                  ") VALUES("
                  "'task30.replay.check', '42', 'INTEGER', "
                  "'Migration replay preservation check');")),
              QStringLiteral("setting seed for migration replay"));

        QSqlQuery insertAudit(fixture.connection());
        check(insertAudit.exec(QStringLiteral(
                  "INSERT INTO audit_logs("
                  "user_id, action, entity_type, entity_id, details"
                  ") VALUES("
                  "NULL, 'TASK30_REPLAY', 'TEST', 0, "
                  "'Migration replay preservation check');")),
              QStringLiteral("audit seed for migration replay"));

        const int settingCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM application_settings "
                "WHERE key='task30.replay.check';"));
        const int settingsAuditCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE action='TASK30_REPLAY';"));

        check(fixture.migrations().applyMigrations(
                  integrationMigrations()),
              QStringLiteral("migration replay without failure"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM schema_migrations")) == 18,
              QStringLiteral("migration replay remains at 18 records"));
        check(settingCountBefore ==
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM application_settings "
                      "WHERE key='task30.replay.check';")),
              QStringLiteral("migration replay preserves settings"));
        check(settingsAuditCountBefore ==
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE action='TASK30_REPLAY';")),
              QStringLiteral("migration replay preserves audit records"));
        check(scalar(QStringLiteral(
                  "SELECT value FROM application_settings "
                  "WHERE key='task30.replay.check';")) == 42,
              QStringLiteral("migration replay preserves setting value"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs "
                  "WHERE action='TASK30_REPLAY' "
                  "AND entity_type='TEST';")) == 1,
              QStringLiteral("migration replay preserves audit value"));

        check(fixture.migrations().pendingMigrations(
                  integrationMigrations()).empty(),
              QStringLiteral("no pending migrations after replay"));

        AuthorizationService accountAuthorization;
        AccountService accountService(accountAuthorization);
        const auto firstAdministrator =
            accountService.createFirstAdministrator(
                QStringLiteral("Task31.4 First Administrator"),
                QStringLiteral("task31.4.first@example.com"),
                QStringLiteral("A task31.4 first password"));
        check(firstAdministrator.success,
              QStringLiteral("first administrator bootstrap"));
        check(!accountService.createFirstAdministrator(
                  QStringLiteral("Task31.4 Second Administrator"),
                  QStringLiteral("task31.4.second@example.com"),
                  QStringLiteral("A task31.4 second password")).success,
              QStringLiteral("second administrator bootstrap rejected"));

        AuthenticationService accountAuthentication;
        const auto firstAdministratorLogin =
            accountAuthentication.authenticate(
                QStringLiteral("task31.4.first@example.com"),
                QStringLiteral("A task31.4 first password"));
        check(firstAdministrator.success &&
                  firstAdministratorLogin.success &&
                  accountAuthorization.establishSession(
                      firstAdministratorLogin.value).success &&
                  accountAuthorization.requireAdministrator().success,
              QStringLiteral("first administrator login and session"));

        RoleRepository roles;

        const auto adminRole = roles.findByName(
            QStringLiteral("ADMIN"));
        check(adminRole.success,
              QStringLiteral("role admin retrieval"));
        const auto employeeRole = roles.findByName(
            QStringLiteral("EMPLOYEE"));
        check(employeeRole.success,
              QStringLiteral("role employee retrieval"));
        check(adminRole.success &&
                  adminRole.value.name() == QStringLiteral("ADMIN"),
              QStringLiteral("role persisted name"));
        check(roles.findById(-1).success == false,
              QStringLiteral("role negative ID rejected"));
        check(roles.findById(999999).success == false,
              QStringLiteral("role missing ID rejected"));
        check(!roles.createRole(
                  QStringLiteral(""),
                  QStringLiteral("Invalid role")).success,
              QStringLiteral("role empty name rejected"));
        check(!roles.createRole(
                  QStringLiteral("MANAGER"),
                  QStringLiteral("Unsupported role")).success,
              QStringLiteral("role unsupported name rejected"));
        check(!roles.createRole(
                  QStringLiteral("ADMIN"),
                  QStringLiteral("Duplicate role")).success,
              QStringLiteral("role duplicate rejected"));
        check(roles.exists(adminRole.value.id()).success &&
                  roles.exists(adminRole.value.id()).value,
              QStringLiteral("role exists check"));
        check(roles.updateRole(
                  adminRole.value.id(),
                  QStringLiteral("ADMIN"),
                  QStringLiteral("Task 30.2 updated description")).success,
              QStringLiteral("protected role description update"));
        check(roles.findById(adminRole.value.id()).success &&
                  roles.findById(adminRole.value.id()).value.description() ==
                      QStringLiteral("Task 30.2 updated description"),
              QStringLiteral("role update persistence"));
        check(!roles.updateRole(
                  employeeRole.value.id(),
                  QStringLiteral("MANAGER"),
                  QStringLiteral("Invalid rename")).success,
              QStringLiteral("protected role rename rejected"));
        check(!roles.deleteRole(adminRole.value.id()).success,
              QStringLiteral("protected role deletion rejected"));
        check(roles.findAll().success &&
                  roles.findAll().value.size() == 2,
              QStringLiteral("role list contains system roles"));

        AccountService accountServiceForAdmin(accountAuthorization);
        const auto accountEmployee =
            accountServiceForAdmin.createEmployee(
                QStringLiteral("Task31.4 Employee"),
                QStringLiteral("task31.4.employee@example.com"),
                QStringLiteral("A task31.4 employee password"),
                true);
        check(accountEmployee.success,
              QStringLiteral("account service employee creation"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs WHERE user_id=") +
                  QString::number(firstAdministrator.value.id()) +
                  QStringLiteral(" AND entity_type='USER' AND action='CREATE' "
                                 "AND entity_id=") +
                  QString::number(accountEmployee.value)) == 1,
              QStringLiteral("employee creation audit actor and entity"));
        const auto accountEmployeeRecord =
            UserRepository().findById(accountEmployee.value);
        check(accountEmployee.success &&
                  accountEmployeeRecord.success &&
                  accountEmployeeRecord.value.roleId() ==
                      employeeRole.value.id(),
              QStringLiteral("account employee role assignment"));

        const auto accountAdmin =
            accountServiceForAdmin.createAdministrator(
                QStringLiteral("Task31.4 Administrator"),
                QStringLiteral("task31.4.administrator@example.com"),
                QStringLiteral("A task31.4 administrator password"),
                true);
        check(accountAdmin.success,
              QStringLiteral("account service administrator creation"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs WHERE user_id=") +
                  QString::number(firstAdministrator.value.id()) +
                  QStringLiteral(" AND entity_type='USER' AND action='CREATE' "
                                 "AND entity_id=") +
                  QString::number(accountAdmin.value)) == 1,
              QStringLiteral("administrator creation audit actor and entity"));
        const auto accountAdminRecord =
            UserRepository().findById(accountAdmin.value);
        check(accountAdmin.success &&
                  accountAdminRecord.success &&
                  accountAdminRecord.value.roleId() ==
                      adminRole.value.id(),
              QStringLiteral("account administrator role assignment"));

        check(accountServiceForAdmin.updateAccount(
                  accountEmployee.value,
                  QStringLiteral("Task31.4 Updated Employee"),
                  QStringLiteral("task31.4.updated.employee@example.com"),
                  employeeRole.value.id(),
                  true).success,
              QStringLiteral("account service employee update"));
        const auto updatedAccountEmployee =
            UserRepository().findById(accountEmployee.value);
        check(updatedAccountEmployee.success &&
                  updatedAccountEmployee.value.fullName() ==
                      QStringLiteral("Task31.4 Updated Employee"),
              QStringLiteral("account service employee update persistence"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs WHERE user_id=") +
                  QString::number(firstAdministrator.value.id()) +
                  QStringLiteral(" AND entity_type='USER' AND action='UPDATE' "
                                 "AND entity_id=") +
                  QString::number(accountEmployee.value)) == 1,
              QStringLiteral("account update audit actor and entity"));

        check(!accountServiceForAdmin.updateAccount(
                  firstAdministrator.value.id(),
                  QStringLiteral("Task31.4 Changed First Admin"),
                  QStringLiteral("task31.4.first@example.com"),
                  employeeRole.value.id(),
                  true).success,
              QStringLiteral("signed-in administrator role change rejected"));

        check(accountServiceForAdmin.resetPassword(
                  accountEmployee.value,
                  QStringLiteral("A task31.4 reset password")).success,
              QStringLiteral("account service password reset"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs WHERE user_id=") +
                  QString::number(firstAdministrator.value.id()) +
                  QStringLiteral(" AND entity_type='USER' "
                                 "AND action='RESET_PASSWORD' AND entity_id=") +
                  QString::number(accountEmployee.value)) == 1,
              QStringLiteral("password reset audit actor and entity"));
        check(!accountServiceForAdmin.resetPassword(
                  accountEmployee.value,
                  QStringLiteral("short")).success,
              QStringLiteral("account service invalid password reset rejected"));
        const auto resetLogin =
            accountAuthentication.authenticate(
                QStringLiteral("task31.4.updated.employee@example.com"),
                QStringLiteral("A task31.4 reset password"));
        check(resetLogin.success,
              QStringLiteral("account service reset password login"));

        QSqlQuery rejectCreateAudit(fixture.connection());
        check(rejectCreateAudit.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task34_reject_user_create_audit "
                  "BEFORE INSERT ON audit_logs WHEN NEW.entity_type='USER' "
                  "AND NEW.action='CREATE' BEGIN "
                  "SELECT RAISE(ABORT,'test account create audit failure'); "
                  "END;")),
              QStringLiteral("account create audit failure injection"));
        const int accountCountBeforeFailedCreate =
            scalar(QStringLiteral("SELECT COUNT(*) FROM users"));
        check(!accountServiceForAdmin.createEmployee(
                  QStringLiteral("Task34 Rolled Back Employee"),
                  QStringLiteral("task34.rollback.employee@example.com"),
                  QStringLiteral("A task34 rollback password"), true).success,
              QStringLiteral("account creation audit failure rejected"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM users")) ==
                      accountCountBeforeFailedCreate &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM users WHERE email="
                      "'task34.rollback.employee@example.com'")) == 0,
              QStringLiteral("account creation rolled back with audit failure"));
        check(rejectCreateAudit.exec(QStringLiteral(
                  "DROP TRIGGER task34_reject_user_create_audit;")),
              QStringLiteral("remove account create audit failure injection"));

        QSqlQuery rejectUpdateAudit(fixture.connection());
        check(rejectUpdateAudit.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task34_reject_user_update_audit "
                  "BEFORE INSERT ON audit_logs WHEN NEW.entity_type='USER' "
                  "AND NEW.action='UPDATE' BEGIN "
                  "SELECT RAISE(ABORT,'test account update audit failure'); "
                  "END;")),
              QStringLiteral("account update audit failure injection"));
        check(!accountServiceForAdmin.updateAccount(
                  accountEmployee.value,
                  QStringLiteral("Task34 Rolled Back Update"),
                  QStringLiteral("task31.4.updated.employee@example.com"),
                  employeeRole.value.id(), true).success,
              QStringLiteral("account update audit failure rejected"));
        check(UserRepository().findById(accountEmployee.value).value.fullName() ==
                  QStringLiteral("Task31.4 Updated Employee"),
              QStringLiteral("account update rolled back with audit failure"));
        check(rejectUpdateAudit.exec(QStringLiteral(
                  "DROP TRIGGER task34_reject_user_update_audit;")),
              QStringLiteral("remove account update audit failure injection"));

        QSqlQuery rejectResetAudit(fixture.connection());
        check(rejectResetAudit.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task34_reject_user_reset_audit "
                  "BEFORE INSERT ON audit_logs WHEN NEW.entity_type='USER' "
                  "AND NEW.action='RESET_PASSWORD' BEGIN "
                  "SELECT RAISE(ABORT,'test password reset audit failure'); "
                  "END;")),
              QStringLiteral("password reset audit failure injection"));
        check(!accountServiceForAdmin.resetPassword(
                  accountEmployee.value,
                  QStringLiteral("A failed reset password")).success,
              QStringLiteral("password reset audit failure rejected"));
        check(AuthenticationService().authenticate(
                  QStringLiteral("task31.4.updated.employee@example.com"),
                  QStringLiteral("A task31.4 reset password")).success,
              QStringLiteral("password reset rolled back with audit failure"));
        check(rejectResetAudit.exec(QStringLiteral(
                  "DROP TRIGGER task34_reject_user_reset_audit;")),
              QStringLiteral("remove password reset audit failure injection"));

        accountAuthorization.clearSession();
        check(!accountServiceForAdmin.createEmployee(
                  QStringLiteral("Task31.4 Unauthorized Employee"),
                  QStringLiteral("task31.4.unauthorized@example.com"),
                  QStringLiteral("A task31.4 unauthorized password"),
                  true).success,
              QStringLiteral("account unauthenticated employee creation denied"));

        AuthorizationService authorization;
        check(!authorization.hasSession(),
              QStringLiteral("authorization no session initially"));
        check(!authorization.currentActor().success,
              QStringLiteral("authorization missing actor rejected"));
        check(!authorization.requireAuthenticated().success,
              QStringLiteral("authorization unauthenticated operation rejected"));
        check(!authorization.requireAdministrator().success,
              QStringLiteral("authorization unauthenticated admin operation rejected"));
        check(!authorization.establishSession(User()).success,
              QStringLiteral("authorization invalid actor ID rejected"));

        UserRepository authorizationUsers;
        const auto employeeActor = authorizationUsers.createUser(
            QStringLiteral("Task31.1 Employee"),
            QStringLiteral("task31.employee@example.com"),
            QStringLiteral("authorization-hash"),
            QStringLiteral("authorization-salt"),
            employeeRole.value.id(),
            true);
        check(employeeActor.success,
              QStringLiteral("authorization employee actor creation"));
        const auto employeeUser =
            authorizationUsers.findById(employeeActor.value);
        check(employeeUser.success &&
                  authorization.establishSession(employeeUser.value).success,
              QStringLiteral("authorization employee session establishment"));
        check(authorization.hasSession(),
              QStringLiteral("authorization employee session active"));
        check(authorization.requireAuthenticated().success,
              QStringLiteral("authorization employee authenticated operation"));
        const auto employeeRoleCheck = authorization.isEmployee();
        check(employeeRoleCheck.success && employeeRoleCheck.value,
              QStringLiteral("authorization employee role recognition"));
        const auto employeeAdminCheck = authorization.isAdministrator();
        check(employeeAdminCheck.success && !employeeAdminCheck.value,
              QStringLiteral("authorization employee admin denial"));
        check(!authorization.requireAdministrator().success,
              QStringLiteral("authorization employee protected operation denied"));

        const auto adminActor = authorizationUsers.createUser(
            QStringLiteral("Task31.1 Administrator"),
            QStringLiteral("task31.admin@example.com"),
            QStringLiteral("authorization-hash"),
            QStringLiteral("authorization-salt"),
            adminRole.value.id(),
            true);
        check(adminActor.success,
              QStringLiteral("authorization administrator actor creation"));
        const auto adminUser =
            authorizationUsers.findById(adminActor.value);
        check(adminUser.success &&
                  authorization.establishSession(adminUser.value).success,
              QStringLiteral("authorization account switching administrator session"));
        check(authorization.isAdministrator().success &&
                  authorization.isAdministrator().value,
              QStringLiteral("authorization administrator role recognition"));
        check(authorization.requireAdministrator().success,
              QStringLiteral("authorization administrator protected operation"));
        check(!authorization.isEmployee().value,
              QStringLiteral("authorization administrator employee denial"));

        authorization.clearSession();
        check(!authorization.hasSession(),
              QStringLiteral("authorization repeated logout clears session"));
        authorization.clearSession();
        check(!authorization.hasSession(),
              QStringLiteral("authorization repeated logout remains clear"));

        check(authorization.establishSession(adminUser.value).success,
              QStringLiteral("authorization session reestablishment"));
        check(authorizationUsers.updateUser(
                  adminActor.value,
                  QStringLiteral("Task31.1 Deactivated Administrator"),
                  QStringLiteral("task31.admin@example.com"),
                  adminRole.value.id(),
                  false).success,
              QStringLiteral("authorization stale actor deactivation"));
        check(!authorization.currentActor().success,
              QStringLiteral("authorization inactive stale actor rejected"));
        check(!authorization.requireAdministrator().success,
              QStringLiteral("authorization inactive actor admin denied"));
        check(!authorization.hasSession(),
              QStringLiteral("authorization stale inactive session rejected"));

        check(authorizationUsers.updateUser(
                  adminActor.value,
                  QStringLiteral("Task31.1 Administrator"),
                  QStringLiteral("task31.admin@example.com"),
                  adminRole.value.id(),
                  true).success,
              QStringLiteral("authorization actor reactivation"));

        check(!authorization.establishSession(
                  User(999999,
                       QStringLiteral("Missing"),
                       QStringLiteral("missing@example.com"),
                       adminRole.value.id(),
                       true,
                       QStringLiteral(""),
                       QStringLiteral(""),
                       QStringLiteral(""))).success,
              QStringLiteral("authorization missing actor rejected"));

        AuthenticationService authentication;
        check(!authentication.authenticate(
                  QStringLiteral("task31.admin@example.com"),
                  QStringLiteral("wrong-password")).success,
              QStringLiteral("authentication failed login rejected"));
        authorization.clearSession();
        check(!authorization.hasSession(),
              QStringLiteral("authentication failed login clears session"));

        const auto successfulLogin = authentication.authenticate(
            QStringLiteral("task31.admin@example.com"),
            QStringLiteral("wrong-password"));
        (void)successfulLogin;
        const auto passwordReset = authentication.resetPassword(
            adminActor.value,
            QStringLiteral("A task31 valid password"));
        check(passwordReset.success,
              QStringLiteral("authentication integration password setup"));
        const auto validLogin = authentication.authenticate(
            QStringLiteral("task31.admin@example.com"),
            QStringLiteral("A task31 valid password"));
        check(validLogin.success &&
                  authorization.establishSession(validLogin.value).success &&
                  authorization.isAdministrator().success &&
                  authorization.isAdministrator().value,
              QStringLiteral("authentication successful login establishes admin session"));

        authorization.clearSession();
        check(!authorization.hasSession(),
              QStringLiteral("authentication logout clears session"));

        check(authorizationUsers.deleteUser(employeeActor.value).success &&
                  authorizationUsers.deleteUser(adminActor.value).success,
              QStringLiteral("authorization test actor cleanup"));

        UserRepository users;

        check(!users.createUser(
                  QStringLiteral(""),
                  QStringLiteral("invalid@example.com"),
                  QStringLiteral("hash"),
                  QStringLiteral("salt"),
                  adminRole.value.id()).success,
              QStringLiteral("user empty name rejected"));
        check(!users.createUser(
                  QStringLiteral("Invalid Email"),
                  QStringLiteral("not-an-email"),
                  QStringLiteral("hash"),
                  QStringLiteral("salt"),
                  adminRole.value.id()).success,
              QStringLiteral("user invalid email rejected"));
        check(!users.createUser(
                  QStringLiteral("Missing Hash"),
                  QStringLiteral("missing.hash@example.com"),
                  QStringLiteral(""),
                  QStringLiteral("salt"),
                  adminRole.value.id()).success,
              QStringLiteral("user empty password hash rejected"));
        check(!users.createUser(
                  QStringLiteral("Missing Salt"),
                  QStringLiteral("missing.salt@example.com"),
                  QStringLiteral("hash"),
                  QStringLiteral(""),
                  adminRole.value.id()).success,
              QStringLiteral("user empty password salt rejected"));
        check(!users.createUser(
                  QStringLiteral("Bad Role"),
                  QStringLiteral("bad.role@example.com"),
                  QStringLiteral("hash"),
                  QStringLiteral("salt"),
                  999999).success,
              QStringLiteral("user invalid foreign key rejected"));

        const auto userCreate = users.createUser(
            QStringLiteral("Task30.2 User"),
            QStringLiteral("TASK30.2.USER@example.com"),
            QStringLiteral("test-hash"),
            QStringLiteral("test-salt"),
            employeeRole.value.id(),
            true);
        check(userCreate.success,
              QStringLiteral("user creation"));
        const int userId = userCreate.value;
        const auto userById = users.findById(userId);
        check(userById.success &&
                  userById.value.fullName() == QStringLiteral("Task30.2 User") &&
                  userById.value.email() == QStringLiteral("task30.2.user@example.com"),
              QStringLiteral("user ID retrieval and persistence"));
        const auto userByEmail = users.findByEmail(
            QStringLiteral("TASK30.2.USER@example.com"));
        check(userByEmail.success &&
                  userByEmail.value.id() == userId,
              QStringLiteral("user case-insensitive email retrieval"));
        check(users.findByRoleId(employeeRole.value.id()).success &&
                  users.findByRoleId(employeeRole.value.id()).value.size() >= 1,
              QStringLiteral("user role lookup"));
        check(users.emailExists(
                  QStringLiteral("task30.2.user@example.com")).success &&
                  users.emailExists(
                      QStringLiteral("task30.2.user@example.com")).value,
              QStringLiteral("user email exists check"));
        check(!users.createUser(
                  QStringLiteral("Duplicate User"),
                  QStringLiteral("TASK30.2.USER@example.com"),
                  QStringLiteral("hash"),
                  QStringLiteral("salt"),
                  employeeRole.value.id()).success,
              QStringLiteral("user duplicate email rejected"));
        check(users.updateUser(
                  userId,
                  QStringLiteral("Task30.2 Updated User"),
                  QStringLiteral("updated.task30.2@example.com"),
                  employeeRole.value.id(),
                  false).success,
              QStringLiteral("user update"));
        const auto updatedUser = users.findById(userId);
        check(updatedUser.success &&
                  updatedUser.value.fullName() ==
                      QStringLiteral("Task30.2 Updated User") &&
                  !updatedUser.value.isActive(),
              QStringLiteral("user update persistence"));
        check(!users.updateUser(
                  userId,
                  QStringLiteral("Invalid User"),
                  QStringLiteral("invalid-email"),
                  employeeRole.value.id(),
                  true).success,
              QStringLiteral("user update invalid email rejected"));
        check(!users.updateUser(
                  userId,
                  QStringLiteral("Invalid Role"),
                  QStringLiteral("valid.updated@example.com"),
                  999999,
                  true).success,
              QStringLiteral("user update invalid role rejected"));
        check(!users.findById(-1).success,
              QStringLiteral("user negative ID rejected"));
        check(!users.findById(999999).success,
              QStringLiteral("user missing ID rejected"));
        check(users.deleteUser(userId).success,
              QStringLiteral("user deletion"));
        check(!users.findById(userId).success &&
                  !users.exists(userId).value,
              QStringLiteral("user deletion persistence"));

        CategoryRepository categories;

        check(!categories.createCategory(
                  QStringLiteral(""),
                  QStringLiteral("Invalid category")).success,
              QStringLiteral("category empty name rejected"));
        const auto categoryCreate = categories.createCategory(
            QStringLiteral("Task30.2 Category"),
            QStringLiteral("Initial category"),
            true);
        check(categoryCreate.success,
              QStringLiteral("category creation"));
        const int categoryId = categoryCreate.value;
        const auto categoryById = categories.findById(categoryId);
        check(categoryById.success &&
                  categoryById.value.name() ==
                      QStringLiteral("Task30.2 Category"),
              QStringLiteral("category ID retrieval"));
        const auto categoryByName = categories.findByName(
            QStringLiteral("Task30.2 Category"));
        check(categoryByName.success &&
                  categoryByName.value.id() == categoryId,
              QStringLiteral("category name retrieval"));
        check(categories.nameExists(
                  QStringLiteral("Task30.2 Category")).success &&
                  categories.nameExists(
                      QStringLiteral("Task30.2 Category")).value,
              QStringLiteral("category duplicate check"));
        check(!categories.createCategory(
                  QStringLiteral("Task30.2 Category"),
                  QStringLiteral("Duplicate")).success,
              QStringLiteral("category duplicate rejected"));
        check(categories.updateCategory(
                  categoryId,
                  QStringLiteral("Task30.2 Updated Category"),
                  QStringLiteral("Updated category"),
                  false).success,
              QStringLiteral("category update"));
        const auto updatedCategory = categories.findById(categoryId);
        check(updatedCategory.success &&
                  updatedCategory.value.name() ==
                      QStringLiteral("Task30.2 Updated Category") &&
                  !updatedCategory.value.isActive(),
              QStringLiteral("category update persistence"));
        check(!categories.updateCategory(
                  categoryId,
                  QStringLiteral(""),
                  QStringLiteral("Invalid"),
                  true).success,
              QStringLiteral("category update empty name rejected"));
        check(!categories.updateCategory(
                  999999,
                  QStringLiteral("Missing"),
                  QStringLiteral("Missing"),
                  true).success,
              QStringLiteral("category missing update rejected"));
        check(categories.deleteCategory(categoryId).success,
              QStringLiteral("category deletion"));
        check(!categories.findById(categoryId).success &&
                  !categories.exists(categoryId).value,
              QStringLiteral("category deletion persistence"));

        const auto secondCategory = categories.createCategory(
            QStringLiteral("Task30.2 Product Category"),
            QStringLiteral("Product parent"),
            true);
        check(secondCategory.success,
              QStringLiteral("product parent category creation"));
        const int productCategoryId = secondCategory.value;

        ProductRepository products;

        check(!products.createProduct(
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("Invalid"),
                  QStringLiteral(""),
                  productCategoryId,
                  100,
                  200,
                  0,
                  5).success,
              QStringLiteral("product empty SKU rejected"));
        check(!products.createProduct(
                  QStringLiteral("TASK30-NEG"),
                  QStringLiteral(""),
                  QStringLiteral("Negative Product"),
                  QStringLiteral(""),
                  productCategoryId,
                  -1,
                  200,
                  0,
                  5).success,
              QStringLiteral("product negative purchase price rejected"));
        check(!products.createProduct(
                  QStringLiteral("TASK30-STOCK"),
                  QStringLiteral(""),
                  QStringLiteral("Negative Stock"),
                  QStringLiteral(""),
                  productCategoryId,
                  100,
                  200,
                  -1,
                  5).success,
              QStringLiteral("product negative stock rejected"));
        check(!products.createProduct(
                  QStringLiteral("TASK30-CATEGORY"),
                  QStringLiteral(""),
                  QStringLiteral("Missing Category"),
                  QStringLiteral(""),
                  999999,
                  100,
                  200,
                  0,
                  5).success,
              QStringLiteral("product invalid category rejected"));

        const auto productCreate = products.createProduct(
            QStringLiteral("TASK30-001"),
            QStringLiteral("BAR-TASK30-001"),
            QStringLiteral("Task30.2 Product"),
            QStringLiteral("Initial product"),
            productCategoryId,
            100,
            250,
            0,
            5,
            true);
        check(productCreate.success,
              QStringLiteral("product creation"));
        const int productId = productCreate.value;
        const auto productById = products.findById(productId);
        check(productById.success &&
                  productById.value.sku() == QStringLiteral("TASK30-001") &&
                  productById.value.categoryId() == productCategoryId,
              QStringLiteral("product ID retrieval and persistence"));
        check(products.findBySku(
                  QStringLiteral("TASK30-001")).success &&
                  products.findBySku(
                      QStringLiteral("TASK30-001")).value.id() == productId,
              QStringLiteral("product SKU retrieval"));
        check(products.skuExists(
                  QStringLiteral("TASK30-001")).success &&
                  products.skuExists(
                      QStringLiteral("TASK30-001")).value,
              QStringLiteral("product SKU exists check"));
        check(!products.createProduct(
                  QStringLiteral("TASK30-001"),
                  QStringLiteral("BAR-DUPLICATE-SKU"),
                  QStringLiteral("Duplicate SKU"),
                  QStringLiteral(""),
                  productCategoryId,
                  100,
                  250,
                  0,
                  5).success,
              QStringLiteral("product duplicate SKU rejected"));
        check(!products.createProduct(
                  QStringLiteral("TASK30-DUP-BARCODE"),
                  QStringLiteral("BAR-TASK30-001"),
                  QStringLiteral("Duplicate Barcode"),
                  QStringLiteral(""),
                  productCategoryId,
                  100,
                  250,
                  0,
                  5).success,
              QStringLiteral("product duplicate barcode rejected"));
        check(products.updateProduct(
                  productId,
                  QStringLiteral("TASK30-001-UPD"),
                  QStringLiteral("BAR-TASK30-001-UPD"),
                  QStringLiteral("Task30.2 Updated Product"),
                  QStringLiteral("Updated product"),
                  productCategoryId,
                  120,
                  275,
                  8,
                  false).success,
              QStringLiteral("product update"));
        const auto updatedProduct = products.findById(productId);
        check(updatedProduct.success &&
                  updatedProduct.value.sku() ==
                      QStringLiteral("TASK30-001-UPD") &&
                  updatedProduct.value.lowStockThreshold() == 8 &&
                  !updatedProduct.value.isActive(),
              QStringLiteral("product update persistence"));
        check(!products.updateProduct(
                  productId,
                  QStringLiteral("TASK30-001-UPD"),
                  QStringLiteral("BAR-TASK30-001-UPD"),
                  QStringLiteral("Invalid Category"),
                  QStringLiteral(""),
                  999999,
                  120,
                  275,
                  8,
                  true).success,
              QStringLiteral("product update invalid category rejected"));
        check(!products.findById(-1).success,
              QStringLiteral("product negative ID rejected"));
        check(!products.findById(999999).success,
              QStringLiteral("product missing ID rejected"));
        check(products.deleteProduct(productId).success,
              QStringLiteral("product deletion"));
        check(!products.findById(productId).success &&
                  !products.exists(productId).value,
              QStringLiteral("product deletion persistence"));

        SupplierRepository suppliers;

        check(!suppliers.createSupplier(
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("supplier empty name rejected"));
        check(!suppliers.createSupplier(
                  QStringLiteral("Invalid Supplier"),
                  QStringLiteral(""),
                  QStringLiteral("invalid-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("supplier invalid email rejected"));
        const auto supplierCreate = suppliers.createSupplier(
            QStringLiteral("Task30.2 Supplier"),
            QStringLiteral("Contact"),
            QStringLiteral("SUPPLIER30@example.com"),
            QStringLiteral("111111"),
            QStringLiteral("Address"),
            QStringLiteral("TAX30"),
            QStringLiteral("Notes"),
            true);
        check(supplierCreate.success,
              QStringLiteral("supplier creation"));
        const int supplierId = supplierCreate.value;
        const auto supplierById = suppliers.findById(supplierId);
        check(supplierById.success &&
                  supplierById.value.name() ==
                      QStringLiteral("Task30.2 Supplier") &&
                  supplierById.value.email() ==
                      QStringLiteral("supplier30@example.com"),
              QStringLiteral("supplier retrieval and persistence"));
        check(suppliers.findByName(
                  QStringLiteral("Task30.2 Supplier")).success &&
                  suppliers.findByName(
                      QStringLiteral("Task30.2 Supplier")).value.size() == 1,
              QStringLiteral("supplier name lookup"));
        check(suppliers.findByEmail(
                  QStringLiteral("SUPPLIER30@example.com")).success &&
                  suppliers.findByEmail(
                      QStringLiteral("SUPPLIER30@example.com")).value.size() == 1,
              QStringLiteral("supplier email lookup"));
        check(suppliers.emailExists(
                  QStringLiteral("SUPPLIER30@example.com")).success &&
                  suppliers.emailExists(
                      QStringLiteral("SUPPLIER30@example.com")).value,
              QStringLiteral("supplier email exists check"));
        check(suppliers.updateSupplier(
                  supplierId,
                  QStringLiteral("Task30.2 Updated Supplier"),
                  QStringLiteral("Updated Contact"),
                  QStringLiteral("UPDATED.SUPPLIER30@example.com"),
                  QStringLiteral("222222"),
                  QStringLiteral("Updated Address"),
                  QStringLiteral("TAX30-UPD"),
                  QStringLiteral("Updated Notes"),
                  false).success,
              QStringLiteral("supplier update"));
        const auto updatedSupplier = suppliers.findById(supplierId);
        check(updatedSupplier.success &&
                  updatedSupplier.value.name() ==
                      QStringLiteral("Task30.2 Updated Supplier") &&
                  !updatedSupplier.value.isActive(),
              QStringLiteral("supplier update persistence"));
        check(!suppliers.updateSupplier(
                  supplierId,
                  QStringLiteral("Invalid Supplier"),
                  QStringLiteral(""),
                  QStringLiteral("bad-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  true).success,
              QStringLiteral("supplier update invalid email rejected"));
        check(!suppliers.findById(-1).success,
              QStringLiteral("supplier negative ID rejected"));
        check(!suppliers.findById(999999).success,
              QStringLiteral("supplier missing ID rejected"));
        check(suppliers.deleteSupplier(supplierId).success,
              QStringLiteral("supplier deletion"));
        check(!suppliers.findById(supplierId).success &&
                  !suppliers.exists(supplierId).value,
              QStringLiteral("supplier deletion persistence"));

        CustomerRepository customers;

        check(!customers.createCustomer(
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("customer empty name rejected"));
        check(!customers.createCustomer(
                  QStringLiteral("Invalid Customer"),
                  QStringLiteral("invalid-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("customer invalid email rejected"));
        const auto customerCreate = customers.createCustomer(
            QStringLiteral("Task30.2 Customer"),
            QStringLiteral("CUSTOMER30@example.com"),
            QStringLiteral("333333"),
            QStringLiteral("Address"),
            QStringLiteral("TAX-CUST-30"),
            QStringLiteral("Notes"),
            true);
        check(customerCreate.success,
              QStringLiteral("customer creation"));
        const int customerId = customerCreate.value;
        const auto customerById = customers.findById(customerId);
        check(customerById.success &&
                  customerById.value.name() ==
                      QStringLiteral("Task30.2 Customer") &&
                  customerById.value.email() ==
                      QStringLiteral("customer30@example.com"),
              QStringLiteral("customer retrieval and persistence"));
        check(customers.findByName(
                  QStringLiteral("Task30.2 Customer")).success &&
                  customers.findByName(
                      QStringLiteral("Task30.2 Customer")).value.size() == 1,
              QStringLiteral("customer name lookup"));
        check(customers.findByEmail(
                  QStringLiteral("CUSTOMER30@example.com")).success &&
                  customers.findByEmail(
                      QStringLiteral("CUSTOMER30@example.com")).value.size() == 1,
              QStringLiteral("customer email lookup"));
        check(customers.findByPhone(
                  QStringLiteral("333333")).success &&
                  customers.findByPhone(
                      QStringLiteral("333333")).value.size() == 1,
              QStringLiteral("customer phone lookup"));
        check(customers.emailExists(
                  QStringLiteral("CUSTOMER30@example.com")).success &&
                  customers.emailExists(
                      QStringLiteral("CUSTOMER30@example.com")).value,
              QStringLiteral("customer email exists check"));
        check(customers.updateCustomer(
                  customerId,
                  QStringLiteral("Task30.2 Updated Customer"),
                  QStringLiteral("UPDATED.CUSTOMER30@example.com"),
                  QStringLiteral("444444"),
                  QStringLiteral("Updated Address"),
                  QStringLiteral("TAX-CUST-30-UPD"),
                  QStringLiteral("Updated Notes"),
                  false).success,
              QStringLiteral("customer update"));
        const auto updatedCustomer = customers.findById(customerId);
        check(updatedCustomer.success &&
                  updatedCustomer.value.name() ==
                      QStringLiteral("Task30.2 Updated Customer") &&
                  !updatedCustomer.value.isActive(),
              QStringLiteral("customer update persistence"));
        check(!customers.updateCustomer(
                  customerId,
                  QStringLiteral("Invalid Customer"),
                  QStringLiteral("bad-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  true).success,
              QStringLiteral("customer update invalid email rejected"));
        check(!customers.findById(-1).success,
              QStringLiteral("customer negative ID rejected"));
        check(!customers.findById(999999).success,
              QStringLiteral("customer missing ID rejected"));
        check(customers.deleteCustomer(customerId).success,
              QStringLiteral("customer deletion"));
        check(!customers.findById(customerId).success &&
                  !customers.exists(customerId).value,
              QStringLiteral("customer deletion persistence"));

        CategoryRepository workflowCategories;
        const auto workflowCategory = workflowCategories.createCategory(
            QStringLiteral("Task30.3 Workflow Category"),
            QStringLiteral("Cross-repository workflow parent"), true);
        check(workflowCategory.success,
              QStringLiteral("workflow category creation"));

        CustomerRepository workflowCustomers;
        const auto workflowCustomer = workflowCustomers.createCustomer(
            QStringLiteral("Task30.3 Customer"),
            QStringLiteral("workflow30.customer@example.com"),
            QStringLiteral("300300"), QStringLiteral("Workflow Address"),
            QStringLiteral("WF-CUST"), QStringLiteral("Workflow customer"), true);
        check(workflowCustomer.success,
              QStringLiteral("workflow customer creation"));

        SupplierRepository workflowSuppliers;
        const auto workflowSupplier = workflowSuppliers.createSupplier(
            QStringLiteral("Task30.3 Supplier"),
            QStringLiteral("Workflow Contact"),
            QStringLiteral("workflow30.supplier@example.com"),
            QStringLiteral("300301"), QStringLiteral("Workflow Supplier Address"),
            QStringLiteral("WF-SUP"), QStringLiteral("Workflow supplier"), true);
        check(workflowSupplier.success,
              QStringLiteral("workflow supplier creation"));

        UserRepository workflowUsers;
        const auto workflowRole = roles.findByName(QStringLiteral("EMPLOYEE"));
        const auto workflowUser = workflowUsers.createUser(
            QStringLiteral("Task30.3 User"),
            QStringLiteral("workflow30.user@example.com"),
            QStringLiteral("workflow-hash"), QStringLiteral("workflow-salt"),
            workflowRole.value.id(), true);
        check(workflowUser.success,
              QStringLiteral("workflow user creation"));
        AuthorizationService employeeAuthorization;
        const auto workflowEmployeeUser =
            workflowUsers.findById(workflowUser.value);
        check(workflowEmployeeUser.success &&
                  employeeAuthorization.establishSession(
                      workflowEmployeeUser.value).success,
              QStringLiteral("workflow employee session"));
        DocumentService employeeDocuments(employeeAuthorization);
        const auto inactiveWorkflowUser = workflowUsers.createUser(
            QStringLiteral("Inactive Task34 User"),
            QStringLiteral("task34.inactive@example.com"),
            QStringLiteral("inactive-hash"),
            QStringLiteral("inactive-salt"),
            workflowRole.value.id(),
            false);
        check(inactiveWorkflowUser.success,
              QStringLiteral("inactive repository actor fixture"));
        const int salesBeforeInactiveRepositoryCall =
            scalar(QStringLiteral("SELECT COUNT(*) FROM sales"));
        check(!SalesRepository().createSale(
                  QStringLiteral("S-TASK34-INACTIVE-ACTOR"),
                  workflowCustomer.value,
                  inactiveWorkflowUser.value,
                  QStringLiteral("2026-12-26"),
                  QStringLiteral("DRAFT"), 0, 0, 0, 0, {}).success,
              QStringLiteral("sales repository rejects inactive audit actor"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM sales")) ==
                  salesBeforeInactiveRepositoryCall,
              QStringLiteral("inactive repository actor creates no sale"));
        const auto workflowAdmin = workflowUsers.createUser(
            QStringLiteral("Task33.6 Workflow Administrator"),
            QStringLiteral("workflow33.admin@example.com"),
            QStringLiteral("workflow-admin-hash"),
            QStringLiteral("workflow-admin-salt"),
            adminRole.value.id(),
            true);
        check(workflowAdmin.success,
              QStringLiteral("credit workflow administrator creation"));
        AuthorizationService creditAuthorization;
        const auto workflowAdminUser =
            workflowUsers.findById(workflowAdmin.value);
        check(workflowAdminUser.success &&
                  creditAuthorization.establishSession(
                      workflowAdminUser.value).success,
              QStringLiteral("credit workflow administrator session"));

        ProductRepository workflowProducts;
        const auto workflowProduct = workflowProducts.createProduct(
            QStringLiteral("TASK30-WORKFLOW"),
            QStringLiteral("BAR-TASK30-WORKFLOW"),
            QStringLiteral("Task30.3 Workflow Product"),
            QStringLiteral("Cross-repository workflow product"),
            workflowCategory.value, 100, 250, 20, 5, true);
        check(workflowProduct.success,
              QStringLiteral("workflow product creation"));

        TradeService trades(employeeAuthorization);
        TradeService adminTrades(creditAuthorization);
        const int saleCountBeforeAuthorizationChecks =
            scalar(QStringLiteral("SELECT COUNT(*) FROM sales"));
        const int purchaseCountBeforeAuthorizationChecks =
            scalar(QStringLiteral("SELECT COUNT(*) FROM purchases"));
        check(!trades.postSale(
                  QStringLiteral("S-TASK34-MISMATCHED-ACTOR"),
                  workflowCustomer.value,
                  workflowAdmin.value,
                  QStringLiteral("2026-12-26"),
                  {{workflowProduct.value, 1, 250, 0, 0}},
                  QStringLiteral("Mismatched actor")).success,
              QStringLiteral("trade service rejects mismatched actor"));
        check(!trades.receivePurchase(
                  QStringLiteral("P-TASK34-EMPLOYEE"),
                  workflowSupplier.value,
                  workflowUser.value,
                  QStringLiteral("2026-12-26"),
                  {{workflowProduct.value, 1, 100, 0, 0}},
                  QStringLiteral("Employee purchase attempt")).success,
              QStringLiteral("trade service rejects employee purchase"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM sales")) ==
                      saleCountBeforeAuthorizationChecks &&
                  scalar(QStringLiteral("SELECT COUNT(*) FROM purchases")) ==
                      purchaseCountBeforeAuthorizationChecks,
              QStringLiteral("rejected trade authorization has no mutations"));
        const auto sale = trades.postSale(
            QStringLiteral("S-TASK30-3"),
            workflowCustomer.value, workflowUser.value,
            QStringLiteral("2026-12-26"),
            {{workflowProduct.value, 2, 250, 1000, 0}},
            QStringLiteral("Task30.3 sale"));
        check(sale.success,
              QStringLiteral("workflow completed sale creation"));

        SalesRepository sales;
        const auto saleRecord = sales.findById(sale.value);
        check(sale.success &&
                  saleRecord.success &&
                  saleRecord.value.status() == QStringLiteral("COMPLETED") &&
                  saleRecord.value.totalMinor() == 550,
              QStringLiteral("workflow sale persistence and total"));

        DocumentService documents(creditAuthorization);
        const auto invoice = employeeDocuments.issueInvoice(
            sale.value, QStringLiteral("INV-TASK30-3"),
            QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
            QStringLiteral("Task30.3 invoice"), workflowUser.value);
        check(invoice.success,
              QStringLiteral("invoice creation workflow"));

        InvoiceRepository invoices;
        const auto invoiceRecord = invoices.findById(invoice.value);
        check(invoice.success &&
                  invoiceRecord.success &&
                  invoiceRecord.value.status() == QStringLiteral("ISSUED") &&
                  invoiceRecord.value.saleId() == sale.value &&
                  invoiceRecord.value.totalMinor() == 550,
              QStringLiteral("invoice persistence and sale relationship"));
        const auto replaceProbe = AuditRepository().append(
            workflowAdmin.value,
            QStringLiteral("TASK34_REPLACE_GUARD"),
            QStringLiteral("AUDIT_TEST"),
            1);
        check(replaceProbe.success,
              QStringLiteral("create audit replace guard fixture"));
        QSqlQuery auditIdQuery(fixture.connection());
        const bool auditIdReady = auditIdQuery.exec(QStringLiteral(
            "SELECT id FROM audit_logs WHERE entity_type='AUDIT_TEST' "
            "AND action='TASK34_REPLACE_GUARD' ORDER BY id DESC LIMIT 1;")) &&
            auditIdQuery.next();
        const int auditId = auditIdReady ? auditIdQuery.value(0).toInt() : 0;
        check(auditIdReady,
              QStringLiteral("find audit replace guard fixture"));
        auditIdQuery.finish();
        if (auditIdReady) {
            check(scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM sqlite_master WHERE type='trigger' "
                      "AND name='trg_audit_logs_prevent_replace'")) == 1,
                  QStringLiteral("audit replace protection trigger installed"));
            check(scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs WHERE id=") +
                      QString::number(auditId)) == 1,
                  QStringLiteral("audit replace fixture row exists"));
            QSqlQuery recursiveTriggerSetting(fixture.connection());
            check(recursiveTriggerSetting.exec(QStringLiteral(
                      "PRAGMA recursive_triggers;")) &&
                      recursiveTriggerSetting.next() &&
                      recursiveTriggerSetting.value(0).toInt() == 1,
                  QStringLiteral("recursive triggers enabled for replace probe"));
            recursiveTriggerSetting.finish();
            QSqlQuery replaceAudit(fixture.connection());
            check(!replaceAudit.exec(QStringLiteral(
                      "INSERT OR REPLACE INTO audit_logs("
                      "id,user_id,action,entity_type,entity_id) VALUES("
                      "%1,%2,'REPLACED','AUDIT_TEST',2);")
                          .arg(auditId)
                          .arg(workflowAdmin.value)),
                  QStringLiteral("audit INSERT OR REPLACE rejected"));
            check(!replaceAudit.exec(QStringLiteral(
                      "INSERT INTO audit_logs("
                      "id,user_id,action,entity_type,entity_id) VALUES("
                      "%1,%2,'UPSERTED','AUDIT_TEST',2) "
                      "ON CONFLICT(id) DO UPDATE SET action=excluded.action;")
                          .arg(auditId)
                          .arg(workflowAdmin.value)),
                  QStringLiteral("audit UPSERT rejected"));
            QSqlQuery preservedAudit(fixture.connection());
            check(preservedAudit.exec(QStringLiteral(
                      "SELECT action FROM audit_logs WHERE id=%1;")
                          .arg(auditId)) &&
                      preservedAudit.next() &&
                      preservedAudit.value(0).toString() ==
                          QStringLiteral("TASK34_REPLACE_GUARD"),
                  QStringLiteral("audit row preserved after replace attempts"));
            preservedAudit.finish();
        }
        const int creditHeadersBeforeInvalidActors =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
        const int creditAuditsBeforeInvalidActors =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE entity_type='CREDIT_NOTE'"));
        const int invoiceCountBeforeUnauthenticatedCall =
            scalar(QStringLiteral("SELECT COUNT(*) FROM invoices"));
        AuthorizationService missingAuthorization;
        DocumentService unauthenticatedDocuments(missingAuthorization);
        check(!unauthenticatedDocuments.issueInvoice(
                  sale.value, QStringLiteral("INV-TASK34-NO-ACTOR"),
                  QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
                  QStringLiteral("Unauthenticated invoice"),
                  workflowAdmin.value).success,
              QStringLiteral("invoice service rejects missing session"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM invoices")) ==
                  invoiceCountBeforeUnauthenticatedCall,
              QStringLiteral("unauthenticated invoice creates no record"));
        check(!documents.creditEntireInvoice(
                   invoice.value, QStringLiteral("CN-TASK33-INVALID-ACTOR-0"),
                   QStringLiteral("2026-12-27"), QStringLiteral("Invalid actor"),
                   0).success,
              QStringLiteral("credit service rejects nonpositive actor"));
        check(!documents.creditEntireInvoice(
                   invoice.value, QStringLiteral("CN-TASK33-MISMATCHED-ACTOR"),
                   QStringLiteral("2026-12-27"), QStringLiteral("Mismatched actor"),
                   workflowUser.value).success,
              QStringLiteral("credit service rejects actor mismatch"));
        check(!unauthenticatedDocuments.creditEntireInvoice(
                   invoice.value,
                   QStringLiteral("CN-TASK33-NO-AUTHORIZATION"),
                   QStringLiteral("2026-12-27"),
                   QStringLiteral("Missing authorization"),
                   workflowAdmin.value).success,
              QStringLiteral("credit service rejects missing authorization"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes")) ==
                      creditHeadersBeforeInvalidActors &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE entity_type='CREDIT_NOTE'")) ==
                      creditAuditsBeforeInvalidActors,
              QStringLiteral("invalid credit actors create no business or audit records"));
        const auto invoiceItems = invoices.findItemsByInvoiceId(invoice.value);
        check(invoice.success &&
                  invoiceItems.success &&
                  invoiceItems.value.size() == 1 &&
                  invoiceItems.value.front().lineTotalMinor() == 500,
              QStringLiteral("invoice item persistence"));
        auto createInvoiceCreditFixture =
            [&](const QString& invoiceStatus,
                int sequence,
                int& invoiceId,
                int& creditNoteId) {
                const QString suffix = QString::number(sequence);
                const auto statusSale = trades.postSale(
                    QStringLiteral("S-TASK33-STATUS-") + suffix,
                    workflowCustomer.value,
                    workflowUser.value,
                    QStringLiteral("2026-12-26"),
                    {{workflowProduct.value, 1, 250, 1000, 0}},
                    QStringLiteral("Invoice eligibility check"));
                check(statusSale.success,
                      QStringLiteral("create invoice status fixture sale %1")
                          .arg(invoiceStatus));
                if (!statusSale.success) {
                    return false;
                }
                const auto statusSaleRecord = sales.findById(statusSale.value);
                const auto statusSaleItems =
                    sales.findItemsBySaleId(statusSale.value);
                if (!statusSaleRecord.success || !statusSaleItems.success ||
                    statusSaleItems.value.empty()) {
                    check(false,
                          QStringLiteral("load invoice status fixture sale"));
                    return false;
                }
                const auto statusInvoice = invoices.createInvoice(
                    QStringLiteral("INV-TASK33-STATUS-") + suffix,
                    statusSale.value,
                    QStringLiteral("2026-12-26"),
                    QStringLiteral("2027-01-26"),
                    QStringLiteral("DRAFT"),
                    statusSaleRecord.value.subtotalMinor(),
                    statusSaleRecord.value.taxMinor(),
                    statusSaleRecord.value.discountMinor(),
                    statusSaleRecord.value.totalMinor(),
                    QStringLiteral("Invoice eligibility check"));
                check(statusInvoice.success,
                      QStringLiteral("create %1 invoice").arg(invoiceStatus));
                if (!statusInvoice.success) {
                    return false;
                }
                const auto& sourceItem = statusSaleItems.value.front();
                const auto statusInvoiceItem = invoices.addInvoiceItem(
                    statusInvoice.value,
                    sourceItem.id(),
                    sourceItem.productId(),
                    QStringLiteral("Task30.3 Workflow Product"),
                    sourceItem.quantity(),
                    sourceItem.unitSellingPriceMinor(),
                    sourceItem.taxRateBasisPoints(),
                    sourceItem.discountMinor());
                if (!statusInvoiceItem.success) {
                    check(false,
                          QStringLiteral("create %1 invoice item")
                              .arg(invoiceStatus));
                    return false;
                }
                CreditNoteRepository directCredits;
                const auto statusCredit = directCredits.createCreditNote(
                    QStringLiteral("CN-TASK33-STATUS-") + suffix,
                    statusInvoice.value,
                    workflowCustomer.value,
                    0,
                    0,
                    QStringLiteral("2026-12-27"),
                    QStringLiteral("DRAFT"),
                    statusSaleRecord.value.subtotalMinor(),
                    statusSaleRecord.value.taxMinor(),
                    0,
                    statusSaleRecord.value.totalMinor(),
                    QStringLiteral("Invoice eligibility check"),
                    {},
                    workflowUser.value);
                check(statusCredit.success,
                      QStringLiteral("create draft credit for %1 invoice")
                          .arg(invoiceStatus));
                if (!statusCredit.success) {
                    return false;
                }
                const auto addedStatusItem = directCredits.addCreditNoteItem(
                    statusCredit.value,
                    statusInvoiceItem.value,
                    sourceItem.productId(),
                    QStringLiteral("Task30.3 Workflow Product"),
                    sourceItem.quantity(),
                    sourceItem.unitSellingPriceMinor(),
                    sourceItem.taxRateBasisPoints(),
                    sourceItem.discountMinor());
                check(addedStatusItem.success,
                      QStringLiteral("add item to %1 invoice credit")
                          .arg(invoiceStatus));
                if (!addedStatusItem.success) {
                    return false;
                }
                if (invoiceStatus != QStringLiteral("DRAFT")) {
                    QSqlQuery setInvoiceStatus(fixture.connection());
                    if (!setInvoiceStatus.exec(
                            QStringLiteral(
                                "UPDATE invoices SET status='%1' WHERE id=%2;")
                                .arg(invoiceStatus)
                                .arg(statusInvoice.value))) {
                        check(false,
                              QStringLiteral("set invoice status to %1")
                                  .arg(invoiceStatus));
                        return false;
                    }
                    check(true,
                          QStringLiteral("set invoice status to %1")
                              .arg(invoiceStatus));
                }
                invoiceId = statusInvoice.value;
                creditNoteId = statusCredit.value;
                return true;
            };
        auto verifyEligibleInvoiceStatus =
            [&](const QString& invoiceStatus, int sequence) {
                int serviceInvoiceId = 0;
                int unusedDraftCreditId = 0;
                if (!createInvoiceCreditFixture(
                        invoiceStatus,
                        sequence * 2,
                        serviceInvoiceId,
                        unusedDraftCreditId)) {
                    return;
                }
                const auto serviceCredit = documents.creditEntireInvoice(
                    serviceInvoiceId,
                    QStringLiteral("CN-TASK33-SERVICE-STATUS-") +
                        QString::number(sequence),
                    QStringLiteral("2026-12-27"),
                    QStringLiteral("Eligible invoice status regression"),
                    workflowAdmin.value);
                check(serviceCredit.success,
                      QStringLiteral(
                          "DocumentService issues credit for %1 invoice")
                          .arg(invoiceStatus));
                if (serviceCredit.success) {
                    const auto issued =
                        CreditNoteRepository().findById(serviceCredit.value);
                    const auto issuedItems =
                        CreditNoteRepository().findItemsByCreditNoteId(
                            serviceCredit.value);
                    check(issued.success &&
                              issued.value.status() ==
                                  QStringLiteral("ISSUED") &&
                              issued.value.invoiceId() == serviceInvoiceId &&
                              issuedItems.success &&
                              issuedItems.value.size() == 1 &&
                              issuedItems.value.front().invoiceItemId() ==
                                  invoices.findItemsByInvoiceId(
                                      serviceInvoiceId).value.front().id(),
                          QStringLiteral(
                              "service credit ownership and issued status for %1")
                              .arg(invoiceStatus));
                }

                int directInvoiceId = 0;
                int directCreditId = 0;
                if (!createInvoiceCreditFixture(
                        invoiceStatus,
                        sequence * 2 + 1,
                        directInvoiceId,
                        directCreditId)) {
                    return;
                }
                QSqlQuery directIssue(fixture.connection());
                const bool directSucceeded = directIssue.exec(
                    QStringLiteral(
                        "UPDATE credit_notes SET status='ISSUED' "
                        "WHERE id=%1;").arg(directCreditId));
                check(directSucceeded,
                      QStringLiteral(
                          "direct SQL issues credit for %1 invoice")
                          .arg(invoiceStatus));
                const auto directIssued =
                    CreditNoteRepository().findById(directCreditId);
                const auto directItems =
                    CreditNoteRepository().findItemsByCreditNoteId(
                        directCreditId);
                check(directIssued.success &&
                          directIssued.value.status() ==
                              QStringLiteral("ISSUED") &&
                          directIssued.value.invoiceId() == directInvoiceId &&
                          directItems.success &&
                          directItems.value.size() == 1 &&
                          directItems.value.front().invoiceItemId() ==
                              invoices.findItemsByInvoiceId(
                                  directInvoiceId).value.front().id(),
                      QStringLiteral(
                          "direct SQL lifecycle and item ownership for %1")
                          .arg(invoiceStatus));
            };
        auto verifyIneligibleInvoiceStatus =
            [&](const QString& invoiceStatus, int sequence) {
                int statusInvoiceId = 0;
                int statusCreditId = 0;
                if (!createInvoiceCreditFixture(
                        invoiceStatus,
                        sequence,
                        statusInvoiceId,
                        statusCreditId)) {
                    return;
                }
                const int creditsBeforeService =
                    scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
                const int auditsBeforeService =
                    scalar(QStringLiteral(
                        "SELECT COUNT(*) FROM audit_logs "
                        "WHERE action='ISSUE' AND entity_type='CREDIT_NOTE'"));
                check(!documents.creditEntireInvoice(
                           statusInvoiceId,
                           QStringLiteral("CN-TASK33-REJECTED-") +
                               QString::number(sequence),
                           QStringLiteral("2026-12-27"),
                           QStringLiteral("Ineligible invoice status regression"),
                           workflowAdmin.value).success,
                      QStringLiteral(
                          "DocumentService rejects credit for %1 invoice")
                          .arg(invoiceStatus));
                check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes")) ==
                              creditsBeforeService &&
                          scalar(QStringLiteral(
                              "SELECT COUNT(*) FROM audit_logs "
                              "WHERE action='ISSUE' "
                              "AND entity_type='CREDIT_NOTE'")) ==
                              auditsBeforeService,
                      QStringLiteral(
                          "rejected %1 service credit has no mutation or audit")
                          .arg(invoiceStatus));

                QSqlQuery directIssue(fixture.connection());
                check(!directIssue.exec(
                          QStringLiteral(
                              "UPDATE credit_notes SET status='ISSUED' "
                              "WHERE id=%1;").arg(statusCreditId)),
                      QStringLiteral(
                          "direct SQL rejects credit for %1 invoice")
                          .arg(invoiceStatus));
                const auto unchangedCredit =
                    CreditNoteRepository().findById(statusCreditId);
                check(unchangedCredit.success &&
                          unchangedCredit.value.status() ==
                              QStringLiteral("DRAFT"),
                      QStringLiteral(
                          "rejected direct credit remains draft (%1)")
                          .arg(invoiceStatus));
            };
        verifyIneligibleInvoiceStatus(QStringLiteral("DRAFT"), 1);
        verifyIneligibleInvoiceStatus(QStringLiteral("VOIDED"), 2);
        verifyIneligibleInvoiceStatus(QStringLiteral("CANCELLED"), 3);
        verifyEligibleInvoiceStatus(QStringLiteral("ISSUED"), 4);
        verifyEligibleInvoiceStatus(QStringLiteral("PAID"), 5);
        verifyEligibleInvoiceStatus(QStringLiteral("PARTIALLY_PAID"), 6);
        verifyEligibleInvoiceStatus(QStringLiteral("OVERDUE"), 7);
        check(!employeeDocuments.issueInvoice(
                  sale.value, QStringLiteral("INV-TASK30-3-DUP"),
                  QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
                  QStringLiteral("Duplicate"), workflowUser.value).success,
              QStringLiteral("duplicate invoice rejected"));
        check(!employeeDocuments.issueInvoice(
                  999999, QStringLiteral("INV-TASK30-3-MISSING"),
                  QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
                  QStringLiteral("Missing sale"), workflowUser.value).success,
              QStringLiteral("invoice missing sale rejected"));

        const auto fullCredit = documents.creditEntireInvoice(
            invoice.value, QStringLiteral("CN-TASK30-3-FULL"),
            QStringLiteral("2026-12-27"), QStringLiteral("Full credit"),
            workflowAdmin.value);
        check(fullCredit.success,
              QStringLiteral("full credit note creation"));
        check(fullCredit.success &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs WHERE entity_type="
                      "'CREDIT_NOTE' AND action='ISSUE' AND entity_id=") +
                      QString::number(fullCredit.value)) == 1,
              QStringLiteral("full credit appends exactly one issue audit"));
        CreditNoteRepository credits(creditAuthorization);
        const auto fullCreditRecord = credits.findById(fullCredit.value);
        check(fullCredit.success &&
                  fullCreditRecord.success &&
                  fullCreditRecord.value.status() == QStringLiteral("ISSUED") &&
                  fullCreditRecord.value.invoiceId() == invoice.value &&
                  fullCreditRecord.value.amountMinor() == 550,
              QStringLiteral("credit note persistence"));
        const auto fullCreditItems =
            credits.findItemsByCreditNoteId(fullCredit.value);
        check(fullCredit.success &&
                  fullCreditItems.success &&
                  fullCreditItems.value.size() == 1 &&
                  fullCreditItems.value.front().quantity() == 2,
              QStringLiteral("credit note item persistence"));
        QSqlQuery replaceIssuedHeader(fixture.connection());
        check(!replaceIssuedHeader.exec(
                  QStringLiteral(
                      "INSERT OR REPLACE INTO credit_notes("
                      "id,credit_note_number,invoice_id,issue_date,status,"
                      "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                      "reason,created_by) "
                      "SELECT id,credit_note_number,invoice_id,issue_date,"
                      "status,subtotal_minor,tax_minor,discount_minor,"
                      "amount_minor,reason,created_by FROM credit_notes "
                      "WHERE id=") +
                  QString::number(fullCredit.value)),
              QStringLiteral(
                  "credit header REPLACE cannot displace issued note"));
        check(!employeeDocuments.voidCreditNote(
                   fullCredit.value, workflowUser.value).success &&
                  credits.findById(fullCredit.value).success &&
                  credits.findById(fullCredit.value).value.status() ==
                      QStringLiteral("ISSUED"),
              QStringLiteral("employee cannot void an issued credit"));
        QSqlQuery ineligibleInvoiceStatus(fixture.connection());
        check(!ineligibleInvoiceStatus.exec(
                  QStringLiteral(
                      "UPDATE invoices SET status='CANCELLED' WHERE id=%1;")
                      .arg(invoice.value)) &&
                  invoices.findById(invoice.value).success &&
                  invoices.findById(invoice.value).value.status() ==
                      QStringLiteral("ISSUED"),
              QStringLiteral(
                  "invoice cannot become ineligible while credit remains issued"));
        check(!documents.creditEntireInvoice(
                  invoice.value, QStringLiteral("CN-TASK30-3-EXCESS"),
                  QStringLiteral("2026-12-27"), QStringLiteral("Excess"),
                  workflowAdmin.value).success,
              QStringLiteral("excess credit rejected"));
        check(documents.voidCreditNote(fullCredit.value, workflowAdmin.value).success,
              QStringLiteral("credit note void workflow"));
        const auto voidedCredit = credits.findById(fullCredit.value);
        check(voidedCredit.success &&
                  voidedCredit.value.status() == QStringLiteral("VOIDED"),
              QStringLiteral("credit void persistence"));
        QSqlQuery replaceVoidedHeader(fixture.connection());
        check(!replaceVoidedHeader.exec(
                  QStringLiteral(
                      "INSERT OR REPLACE INTO credit_notes("
                      "id,credit_note_number,invoice_id,issue_date,status,"
                      "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                      "reason,created_by) "
                      "SELECT id,credit_note_number,invoice_id,issue_date,"
                      "status,subtotal_minor,tax_minor,discount_minor,"
                      "amount_minor,reason,created_by FROM credit_notes "
                      "WHERE id=") +
                  QString::number(fullCredit.value)),
              QStringLiteral(
                  "credit header REPLACE cannot displace voided note"));
        const int voidAuditsAfterSuccess =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE action='VOID' AND entity_type='CREDIT_NOTE'"));
        check(!documents.voidCreditNote(
                   fullCredit.value, workflowAdmin.value).success &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE action='VOID' AND entity_type='CREDIT_NOTE'")) ==
                      voidAuditsAfterSuccess,
              QStringLiteral("repeated credit void creates no second audit"));
        QSqlQuery rejectIssueAudit(fixture.connection());
        check(rejectIssueAudit.exec(QStringLiteral(
                  "CREATE TRIGGER task336_reject_credit_issue_audit "
                  "BEFORE INSERT ON audit_logs "
                  "WHEN NEW.action='ISSUE' "
                  "AND NEW.entity_type='CREDIT_NOTE' "
                  "BEGIN SELECT RAISE(ABORT,'injected issue audit failure'); END;")),
              QStringLiteral("install issue audit failure injection"));
        const int headersBeforeAuditFailure =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
        const int itemsBeforeAuditFailure =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_note_items"));
        const int issueAuditsBeforeAuditFailure =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE action='ISSUE' AND entity_type='CREDIT_NOTE'"));
        check(!documents.creditEntireInvoice(
                   invoice.value, QStringLiteral("CN-TASK33-ISSUE-AUDIT-FAIL"),
                   QStringLiteral("2026-12-27"), QStringLiteral("Audit rollback"),
                   workflowAdmin.value).success,
              QStringLiteral("credit issuance audit failure is reported"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes")) ==
                      headersBeforeAuditFailure &&
                  scalar(QStringLiteral("SELECT COUNT(*) FROM credit_note_items")) ==
                      itemsBeforeAuditFailure &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE action='ISSUE' AND entity_type='CREDIT_NOTE'")) ==
                      issueAuditsBeforeAuditFailure,
              QStringLiteral("failed issuance audit rolls back all credit data"));
        QSqlQuery removeIssueAuditFailure(fixture.connection());
        check(removeIssueAuditFailure.exec(QStringLiteral(
                  "DROP TRIGGER task336_reject_credit_issue_audit;")),
              QStringLiteral("remove issue audit failure injection"));

        const auto saleForPartial = trades.postSale(
            QStringLiteral("S-TASK30-3-PARTIAL"),
            workflowCustomer.value, workflowUser.value,
            QStringLiteral("2026-12-26"),
            {{workflowProduct.value, 2, 250, 1000, 0}},
            QStringLiteral("Partial credit sale"));
        check(saleForPartial.success,
              QStringLiteral("partial-credit prerequisite sale"));
        const auto partialInvoice = employeeDocuments.issueInvoice(
            saleForPartial.value, QStringLiteral("INV-TASK30-3-PARTIAL"),
            QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
            QStringLiteral("Partial credit invoice"), workflowUser.value);
        check(partialInvoice.success,
              QStringLiteral("partial-credit invoice"));
        const auto partialItems =
            invoices.findItemsByInvoiceId(partialInvoice.value);
        check(partialInvoice.success &&
                  partialItems.success &&
                  !partialItems.value.empty(),
              QStringLiteral("partial-credit invoice item"));
        const int partialHeadersBeforeEmployeeAttempt =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
        const int partialAuditsBeforeEmployeeAttempt =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE action='ISSUE' AND entity_type='CREDIT_NOTE'"));
        check(!employeeDocuments.creditItems(
                   partialInvoice.value,
                   QStringLiteral("CN-TASK33-EMPLOYEE-PARTIAL"),
                   QStringLiteral("2026-12-27"),
                   QStringLiteral("Employee partial credit"),
                   workflowUser.value,
                   {{partialItems.value.front().id(), 1}}).success,
              QStringLiteral("employee cannot issue partial credit"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes")) ==
                      partialHeadersBeforeEmployeeAttempt &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE action='ISSUE' AND entity_type='CREDIT_NOTE'")) ==
                      partialAuditsBeforeEmployeeAttempt,
              QStringLiteral("employee partial-credit denial has no mutations or audit"));
        const auto partialCredit = documents.creditItems(
            partialInvoice.value, QStringLiteral("CN-TASK30-3-PARTIAL"),
            QStringLiteral("2026-12-27"), QStringLiteral("Partial credit"),
            workflowAdmin.value,
            {{partialItems.value.front().id(), 1}});
        check(partialCredit.success,
              QStringLiteral("partial credit workflow"));
        const auto partialCreditRecord = credits.findById(partialCredit.value);
        check(partialCredit.success &&
                  partialCreditRecord.success &&
                  partialCreditRecord.value.amountMinor() == 275 &&
                  credits.findItemsByCreditNoteId(partialCredit.value).value.size() == 1,
              QStringLiteral("partial credit total and item persistence"));

        const auto secondPartialCredit = documents.creditItems(
            partialInvoice.value,
            QStringLiteral("CN-TASK30-3-PARTIAL-2"),
            QStringLiteral("2026-12-27"),
            QStringLiteral("Second partial credit"),
            workflowAdmin.value,
            {{partialItems.value.front().id(), 1}});
        check(secondPartialCredit.success,
              QStringLiteral("exact cumulative partial credit limit"));
        const int notesBeforeExcessCredit =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
        check(!documents.creditItems(
                  partialInvoice.value,
                  QStringLiteral("CN-TASK30-3-PARTIAL-EXCESS"),
                  QStringLiteral("2026-12-27"),
                  QStringLiteral("Excess partial credit"),
                  workflowAdmin.value,
                  {{partialItems.value.front().id(), 1}}).success,
              QStringLiteral("cumulative partial credit excess rejected"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes")) ==
                  notesBeforeExcessCredit,
              QStringLiteral("failed service issuance leaves no partial header"));

        const auto thirdCreditAttempt =
            credits.addCreditNoteItem(
                secondPartialCredit.value,
                partialItems.value.front().id(),
                partialItems.value.front().productId(),
                partialItems.value.front().productDescription(),
                1,
                partialItems.value.front().unitSellingPriceMinor(),
                partialItems.value.front().taxRateBasisPoints(),
                0);
        check(!thirdCreditAttempt.success,
              QStringLiteral("direct credit item cumulative quantity trigger rejected"));

        check(documents.voidCreditNote(partialCredit.value, workflowAdmin.value).success &&
                  documents.voidCreditNote(secondPartialCredit.value, workflowAdmin.value).success,
              QStringLiteral("voided partial credits release quantity"));
        const auto afterVoidCredit = documents.creditItems(
            partialInvoice.value,
            QStringLiteral("CN-TASK30-3-AFTER-VOID"),
            QStringLiteral("2026-12-28"),
            QStringLiteral("Credit after void"),
            workflowAdmin.value,
            {{partialItems.value.front().id(), 2}});
        check(afterVoidCredit.success,
              QStringLiteral("voided credits release cumulative quantity"));

        QSqlQuery crossCreditHeader(fixture.connection());
        check(crossCreditHeader.exec(
                  QStringLiteral(
                      "INSERT INTO credit_notes("
                      "credit_note_number,invoice_id,issue_date,status,"
                      "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                      "reason,created_by"
                      ") VALUES("
                      "'CN-TASK33-CROSS',") +
                  QString::number(partialInvoice.value) +
                  QStringLiteral(
                      ",'2026-12-28','DRAFT',0,0,0,0,"
                      "'Cross-invoice validation',") +
                  QString::number(workflowUser.value) +
                  QStringLiteral(");")),
              QStringLiteral("cross-invoice credit header direct SQL insert"));
        const int crossHeaderId =
            crossCreditHeader.lastInsertId().toInt();
        QSqlQuery crossCreditItem(fixture.connection());
        check(!crossCreditItem.exec(
                  QStringLiteral(
                      "INSERT INTO credit_note_items("
                      "credit_note_id,invoice_item_id,product_id,"
                      "product_description,quantity,"
                      "unit_selling_price_minor,tax_rate_basis_points,"
                      "discount_minor,line_total_minor"
                      ") VALUES(") +
                  QString::number(crossHeaderId) +
                  QStringLiteral(",") +
                  QString::number(invoiceItems.value.front().id()) +
                  QStringLiteral(",") +
                  QString::number(workflowProduct.value) +
                  QStringLiteral(
                      ",'Cross invoice item',1,250,1000,0,250);")),
              QStringLiteral("cross-invoice direct credit item rejected"));

        QSqlQuery nullCreditHeader(fixture.connection());
        check(nullCreditHeader.exec(
                  QStringLiteral(
                      "INSERT INTO credit_notes("
                      "credit_note_number,invoice_id,issue_date,status,"
                      "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                      "reason,created_by"
                      ") VALUES("
                      "'CN-TASK33-NULL',") +
                  QString::number(partialInvoice.value) +
                  QStringLiteral(
                      ",'2026-12-28','DRAFT',0,0,0,0,"
                      "'NULL item validation',") +
                  QString::number(workflowUser.value) +
                  QStringLiteral(");")),
              QStringLiteral("NULL invoice-item credit header direct SQL insert"));
        const int nullHeaderId =
            nullCreditHeader.lastInsertId().toInt();
        QSqlQuery nullCreditItem(fixture.connection());
        check(!nullCreditItem.exec(
                  QStringLiteral(
                      "INSERT INTO credit_note_items("
                      "credit_note_id,invoice_item_id,product_id,"
                      "product_description,quantity,"
                      "unit_selling_price_minor,tax_rate_basis_points,"
                      "discount_minor,line_total_minor"
                      ") VALUES(") +
                  QString::number(nullHeaderId) +
                  QStringLiteral(",NULL,") +
                  QString::number(workflowProduct.value) +
                  QStringLiteral(
                      ",'NULL invoice item',1,250,1000,0,250);")),
              QStringLiteral("NULL invoice-item direct credit rejected"));

        const auto draftCredit = credits.createCreditNote(
            QStringLiteral("CN-TASK33-DRAFT"),
            invoice.value,
            workflowCustomer.value,
            0,
            0,
            QStringLiteral("2026-12-28"),
            QStringLiteral("DRAFT"),
            250,
            25,
            0,
            275,
            QStringLiteral("Draft lifecycle test"),
            {},
            workflowUser.value);
        check(draftCredit.success,
              QStringLiteral("repository creates a draft credit note"));
        if (draftCredit.success) {
            CreditNoteRepository unauthenticatedCreditRepository;
            check(!unauthenticatedCreditRepository.issueCreditNote(
                      draftCredit.value).success &&
                      !unauthenticatedCreditRepository.updateCreditNote(
                          draftCredit.value, {}, 0, 0, 0, 0, {},
                          QStringLiteral("VOIDED"), 0, 0, 0, 0, {}, {}).success &&
                      !unauthenticatedCreditRepository.deleteCreditNote(
                          draftCredit.value).success,
                  QStringLiteral(
                      "credit repository lifecycle mutations require administrator session"));
            check(credits.findById(draftCredit.value).success &&
                      credits.findById(draftCredit.value).value.status() ==
                          QStringLiteral("DRAFT"),
                  QStringLiteral(
                      "unauthorized repository lifecycle calls preserve draft"));
            const QString itemInsert =
                QStringLiteral(
                    "INSERT INTO credit_note_items("
                    "credit_note_id,invoice_item_id,product_description,"
                    "quantity,unit_selling_price_minor,tax_rate_basis_points,"
                    "discount_minor,line_total_minor) VALUES(") +
                QString::number(draftCredit.value) +
                QStringLiteral(",") +
                QString::number(invoiceItems.value.front().id()) +
                QStringLiteral(",'Invalid quantity',") +
                QStringLiteral("%1,0,0,0,0);");
            const QStringList invalidQuantities{
                QStringLiteral("0.5"),
                QStringLiteral("'1'"),
                QStringLiteral("0"),
                QStringLiteral("-1"),
                QStringLiteral("2147483648")
            };
            for (const QString& quantity : invalidQuantities) {
                QSqlQuery invalidQuantity(fixture.connection());
                check(!invalidQuantity.exec(
                          itemInsert.arg(quantity)),
                      QStringLiteral(
                          "direct SQL rejects invalid quantity %1").arg(quantity));
            }

            QSqlQuery replaceHeader(fixture.connection());
            check(!replaceHeader.exec(
                      QStringLiteral(
                          "INSERT OR REPLACE INTO credit_notes("
                          "id,credit_note_number,invoice_id,issue_date,status,"
                          "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                          "reason,created_by) "
                          "SELECT id,credit_note_number,invoice_id,issue_date,"
                          "status,subtotal_minor,tax_minor,discount_minor,"
                          "amount_minor,reason,created_by FROM credit_notes "
                          "WHERE id=") +
                      QString::number(draftCredit.value)),
                  QStringLiteral("credit header REPLACE cannot displace draft"));
            QSqlQuery upsertHeader(fixture.connection());
            check(!upsertHeader.exec(
                      QStringLiteral(
                          "INSERT INTO credit_notes("
                          "id,credit_note_number,invoice_id,issue_date,status,"
                          "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                          "reason,created_by) "
                          "SELECT id,credit_note_number,invoice_id,issue_date,"
                          "status,subtotal_minor,tax_minor,discount_minor,"
                          "amount_minor,reason,created_by FROM credit_notes "
                          "WHERE id=") +
                      QString::number(draftCredit.value) +
                      QStringLiteral(
                          " ON CONFLICT(id) DO UPDATE SET status='VOIDED';")),
                  QStringLiteral("credit header UPSERT cannot bypass lifecycle"));
            check(credits.findById(draftCredit.value).success &&
                      credits.findById(draftCredit.value).value.status() ==
                          QStringLiteral("DRAFT"),
                  QStringLiteral("rejected header replacement preserves draft"));
        }
        check(draftCredit.success &&
                  !credits.issueCreditNote(draftCredit.value).success,
              QStringLiteral("empty draft cannot be issued"));
        if (draftCredit.success) {
            const auto draftRecord = credits.findById(draftCredit.value);
            check(draftRecord.success &&
                      draftRecord.value.status() == QStringLiteral("DRAFT"),
                  QStringLiteral("failed empty issuance preserves draft"));
        }
        check(!credits.createCreditNote(
                   QStringLiteral("CN-TASK33-REPOSITORY-ISSUED"),
                   invoice.value,
                   workflowCustomer.value,
                   0,
                   0,
                   QStringLiteral("2026-12-28"),
                   QStringLiteral("ISSUED"),
                   250,
                   25,
                   0,
                   275,
                   QStringLiteral("Direct repository issue rejected"),
                   {},
                   workflowUser.value).success,
              QStringLiteral("repository cannot create an issued header"));
        QSqlQuery directIssuedHeader(fixture.connection());
        check(!directIssuedHeader.exec(
                  QStringLiteral(
                      "INSERT INTO credit_notes("
                      "credit_note_number,invoice_id,issue_date,status,"
                      "subtotal_minor,tax_minor,discount_minor,amount_minor,"
                      "reason,created_by) VALUES("
                      "'CN-TASK33-DIRECT-SQL-ISSUED',") +
                  QString::number(invoice.value) +
                  QStringLiteral(
                      ",'2026-12-28','ISSUED',250,25,0,275,"
                      "'Direct SQL issue rejected',") +
                  QString::number(workflowUser.value) +
                  QStringLiteral(");")),
              QStringLiteral("direct SQL cannot create an issued header"));

        if (draftCredit.success) {
            const auto& originalItem = invoiceItems.value.front();
            check(!credits.addCreditNoteItem(
                       draftCredit.value, 0, originalItem.productId(),
                       originalItem.productDescription(), 1,
                       originalItem.unitSellingPriceMinor(),
                       originalItem.taxRateBasisPoints(), 0).success,
                  QStringLiteral("repository rejects zero invoice-item ID"));
            check(!credits.addCreditNoteItem(
                       draftCredit.value, -1, originalItem.productId(),
                       originalItem.productDescription(), 1,
                       originalItem.unitSellingPriceMinor(),
                       originalItem.taxRateBasisPoints(), 0).success,
                  QStringLiteral("repository rejects negative invoice-item ID"));
            check(!credits.addCreditNoteItem(
                       draftCredit.value, 999999, originalItem.productId(),
                       originalItem.productDescription(), 1,
                       originalItem.unitSellingPriceMinor(),
                       originalItem.taxRateBasisPoints(), 0).success,
                  QStringLiteral("repository rejects nonexistent invoice-item ID"));
            check(!credits.addCreditNoteItem(
                       draftCredit.value,
                       partialItems.value.front().id(),
                       partialItems.value.front().productId(),
                       partialItems.value.front().productDescription(),
                       1,
                       partialItems.value.front().unitSellingPriceMinor(),
                       partialItems.value.front().taxRateBasisPoints(),
                       0).success,
                  QStringLiteral("repository rejects cross-invoice item"));

            const auto addedDraftItem = credits.addCreditNoteItem(
                draftCredit.value, originalItem.id(), originalItem.productId(),
                originalItem.productDescription(), 1,
                originalItem.unitSellingPriceMinor(),
                originalItem.taxRateBasisPoints(), 0);
            check(addedDraftItem.success,
                  QStringLiteral("repository accepts valid same-invoice draft item"));
            if (addedDraftItem.success) {
                QSqlQuery invalidQuantityUpdate(fixture.connection());
                check(!invalidQuantityUpdate.exec(
                          QStringLiteral(
                              "UPDATE credit_note_items SET quantity=0.5 "
                              "WHERE id=") +
                          QString::number(addedDraftItem.value)),
                      QStringLiteral(
                          "credit item UPDATE cannot store fractional quantity"));
            }

            const auto replacementDraft = credits.createCreditNote(
                QStringLiteral("CN-TASK33-REPLACE"),
                invoice.value,
                workflowCustomer.value,
                0,
                0,
                QStringLiteral("2026-12-28"),
                QStringLiteral("DRAFT"),
                250,
                25,
                0,
                275,
                QStringLiteral("Replace trigger test"),
                {},
                workflowUser.value);
            check(replacementDraft.success,
                  QStringLiteral("replacement test draft creation"));
            if (replacementDraft.success) {
                auto replacementInsert = [&](int itemId, int targetCreditId) {
                    QSqlQuery q(fixture.connection());
                    q.prepare(QStringLiteral(
                        "INSERT OR REPLACE INTO credit_note_items("
                        "id,credit_note_id,invoice_item_id,product_id,"
                        "product_description,quantity,unit_selling_price_minor,"
                        "tax_rate_basis_points,discount_minor,line_total_minor) "
                        "VALUES(:id,:credit,:invoice_item,:product,:description,"
                        "1,:unit,:tax,0,:line);"));
                    q.bindValue(QStringLiteral(":id"), itemId);
                    q.bindValue(QStringLiteral(":credit"), targetCreditId);
                    q.bindValue(
                        QStringLiteral(":invoice_item"), originalItem.id());
                    q.bindValue(
                        QStringLiteral(":product"), originalItem.productId());
                    q.bindValue(
                        QStringLiteral(":description"),
                        originalItem.productDescription());
                    q.bindValue(
                        QStringLiteral(":unit"),
                        originalItem.unitSellingPriceMinor());
                    q.bindValue(
                        QStringLiteral(":tax"),
                        originalItem.taxRateBasisPoints());
                    q.bindValue(
                        QStringLiteral(":line"),
                        originalItem.unitSellingPriceMinor());
                    return q.exec();
                };
                const auto addedReplacementItem = credits.addCreditNoteItem(
                    replacementDraft.value, originalItem.id(),
                    originalItem.productId(),
                    originalItem.productDescription(), 1,
                    originalItem.unitSellingPriceMinor(),
                    originalItem.taxRateBasisPoints(), 0);
                check(addedReplacementItem.success,
                      QStringLiteral("unique-conflict draft item seed"));
                if (addedReplacementItem.success) {
                    check(!replacementInsert(
                              addedReplacementItem.value + 1000000,
                              replacementDraft.value),
                          QStringLiteral(
                              "REPLACE cannot displace a composite unique key"));
                    check(scalar(QStringLiteral(
                              "SELECT COUNT(*) FROM credit_note_items "
                              "WHERE credit_note_id=") +
                              QString::number(replacementDraft.value) +
                              QStringLiteral(" AND invoice_item_id=") +
                              QString::number(originalItem.id())) == 1,
                          QStringLiteral(
                              "rejected unique-key REPLACE preserves item"));
                    QSqlQuery upsertUnique(fixture.connection());
                    upsertUnique.prepare(QStringLiteral(
                        "INSERT INTO credit_note_items("
                        "credit_note_id,invoice_item_id,product_id,"
                        "product_description,quantity,unit_selling_price_minor,"
                        "tax_rate_basis_points,discount_minor,line_total_minor) "
                        "VALUES(:credit,:invoice_item,:product,:description,"
                        "1,:unit,:tax,0,:line) "
                        "ON CONFLICT(credit_note_id,invoice_item_id) "
                        "DO UPDATE SET quantity=excluded.quantity;"));
                    upsertUnique.bindValue(
                        QStringLiteral(":credit"), replacementDraft.value);
                    upsertUnique.bindValue(
                        QStringLiteral(":invoice_item"), originalItem.id());
                    upsertUnique.bindValue(
                        QStringLiteral(":product"), originalItem.productId());
                    upsertUnique.bindValue(
                        QStringLiteral(":description"),
                        originalItem.productDescription());
                    upsertUnique.bindValue(
                        QStringLiteral(":unit"),
                        originalItem.unitSellingPriceMinor());
                    upsertUnique.bindValue(
                        QStringLiteral(":tax"),
                        originalItem.taxRateBasisPoints());
                    upsertUnique.bindValue(
                        QStringLiteral(":line"),
                        originalItem.unitSellingPriceMinor());
                    check(!upsertUnique.exec(),
                          QStringLiteral(
                              "unique-key UPSERT cannot modify a credit item"));
                    check(scalar(QStringLiteral(
                              "SELECT quantity FROM credit_note_items WHERE id=") +
                              QString::number(addedReplacementItem.value)) == 1,
                          QStringLiteral(
                              "rejected unique-key UPSERT preserves credit item"));

                    check(credits.issueCreditNote(draftCredit.value).success,
                          QStringLiteral("valid draft transitions to issued"));

                    const auto primaryReplacementDraft =
                        credits.createCreditNote(
                            QStringLiteral("CN-TASK33-REPLACE-PRIMARY"),
                            invoice.value,
                            workflowCustomer.value,
                            0,
                            0,
                            QStringLiteral("2026-12-28"),
                            QStringLiteral("DRAFT"),
                            250,
                            25,
                            0,
                            275,
                            QStringLiteral("Primary-key replacement test"),
                            {},
                            workflowUser.value);
                    check(primaryReplacementDraft.success,
                          QStringLiteral("primary-key replacement draft"));
                    const int itemCountBeforeReplace =
                        scalar(QStringLiteral(
                            "SELECT COUNT(*) FROM credit_note_items"));
                    check(primaryReplacementDraft.success &&
                              !replacementInsert(
                                  addedDraftItem.value,
                                  primaryReplacementDraft.value),
                          QStringLiteral(
                              "REPLACE cannot displace an issued item primary key"));
                    check(scalar(QStringLiteral(
                              "SELECT COUNT(*) FROM credit_note_items")) ==
                              itemCountBeforeReplace,
                          QStringLiteral(
                              "rejected primary-key REPLACE preserves item count"));
                    check(scalar(QStringLiteral(
                              "SELECT COUNT(*) FROM credit_note_items "
                              "WHERE id=") +
                              QString::number(addedDraftItem.value) +
                              QStringLiteral(" AND credit_note_id=") +
                              QString::number(draftCredit.value)) == 1,
                          QStringLiteral(
                              "rejected primary-key REPLACE preserves issued owner"));

                    QSqlQuery issuedItemUpdate(fixture.connection());
                    issuedItemUpdate.prepare(QStringLiteral(
                        "UPDATE credit_note_items SET invoice_item_id=:other "
                        "WHERE id=:id;"));
                    issuedItemUpdate.bindValue(
                        QStringLiteral(":other"),
                        partialItems.value.front().id());
                    issuedItemUpdate.bindValue(
                        QStringLiteral(":id"), addedDraftItem.value);
                    check(!issuedItemUpdate.exec(),
                          QStringLiteral("issued credit item UPDATE is rejected"));
                    QSqlQuery issuedItemDelete(fixture.connection());
                    issuedItemDelete.prepare(QStringLiteral(
                        "DELETE FROM credit_note_items WHERE id=:id;"));
                    issuedItemDelete.bindValue(
                        QStringLiteral(":id"), addedDraftItem.value);
                    check(!issuedItemDelete.exec(),
                          QStringLiteral("issued credit item DELETE is rejected"));

                    QSqlQuery upsertIssued(fixture.connection());
                    upsertIssued.prepare(QStringLiteral(
                        "INSERT INTO credit_note_items("
                        "id,credit_note_id,invoice_item_id,product_id,"
                        "product_description,quantity,unit_selling_price_minor,"
                        "tax_rate_basis_points,discount_minor,line_total_minor) "
                        "VALUES(:id,:credit,:invoice_item,:product,:description,"
                        "1,:unit,:tax,0,:line) "
                        "ON CONFLICT(id) DO UPDATE SET quantity=2;"));
                    upsertIssued.bindValue(
                        QStringLiteral(":id"), addedDraftItem.value);
                    upsertIssued.bindValue(
                        QStringLiteral(":credit"), replacementDraft.value);
                    upsertIssued.bindValue(
                        QStringLiteral(":invoice_item"), originalItem.id());
                    upsertIssued.bindValue(
                        QStringLiteral(":product"), originalItem.productId());
                    upsertIssued.bindValue(
                        QStringLiteral(":description"),
                        originalItem.productDescription());
                    upsertIssued.bindValue(
                        QStringLiteral(":unit"),
                        originalItem.unitSellingPriceMinor());
                    upsertIssued.bindValue(
                        QStringLiteral(":tax"),
                        originalItem.taxRateBasisPoints());
                    upsertIssued.bindValue(
                        QStringLiteral(":line"),
                        originalItem.unitSellingPriceMinor());
                    check(!upsertIssued.exec(),
                          QStringLiteral("UPSERT cannot modify an issued item"));
                    check(scalar(QStringLiteral(
                              "SELECT quantity FROM credit_note_items WHERE id=") +
                              QString::number(addedDraftItem.value)) == 1,
                          QStringLiteral("rejected UPSERT preserves issued item"));
                }
                check(credits.issueCreditNote(replacementDraft.value).success,
                      QStringLiteral("replacement-test draft issues normally"));
            }

            QSqlQuery rejectVoidAudit(fixture.connection());
            check(rejectVoidAudit.exec(QStringLiteral(
                      "CREATE TRIGGER task336_reject_credit_void_audit "
                      "BEFORE INSERT ON audit_logs "
                      "WHEN NEW.action='VOID' "
                      "AND NEW.entity_type='CREDIT_NOTE' "
                      "BEGIN SELECT RAISE(ABORT,'injected void audit failure'); END;")),
                  QStringLiteral("install void audit failure injection"));
            const int voidAuditsBeforeFailure =
                scalar(QStringLiteral(
                    "SELECT COUNT(*) FROM audit_logs "
                    "WHERE action='VOID' AND entity_type='CREDIT_NOTE'"));
            check(!documents.voidCreditNote(
                       draftCredit.value, workflowAdmin.value).success,
                  QStringLiteral("credit void audit failure is reported"));
            const auto afterFailedVoidAudit =
                credits.findById(draftCredit.value);
            check(afterFailedVoidAudit.success &&
                      afterFailedVoidAudit.value.status() ==
                          QStringLiteral("ISSUED") &&
                      scalar(QStringLiteral(
                          "SELECT COUNT(*) FROM audit_logs "
                          "WHERE action='VOID' AND entity_type='CREDIT_NOTE'")) ==
                          voidAuditsBeforeFailure,
                  QStringLiteral(
                      "failed void audit rolls back status and audit records"));
            QSqlQuery removeVoidAuditFailure(fixture.connection());
            check(removeVoidAuditFailure.exec(QStringLiteral(
                      "DROP TRIGGER task336_reject_credit_void_audit;")),
                  QStringLiteral("remove void audit failure injection"));

            check(documents.voidCreditNote(
                      draftCredit.value, workflowAdmin.value).success,
                  QStringLiteral("issued lifecycle note can be voided"));
            check(!credits.issueCreditNote(draftCredit.value).success,
                  QStringLiteral("voided credit note cannot be reissued"));
            const auto afterLifecycleVoid = credits.createCreditNote(
                QStringLiteral("CN-TASK33-AFTER-VOID"),
                invoice.value,
                workflowCustomer.value,
                0,
                0,
                QStringLiteral("2026-12-28"),
                QStringLiteral("DRAFT"),
                250,
                25,
                0,
                275,
                QStringLiteral("Credit quantity released"),
                {},
                workflowUser.value);
            if (afterLifecycleVoid.success) {
                const auto addedAfterVoid = credits.addCreditNoteItem(
                    afterLifecycleVoid.value, originalItem.id(),
                    originalItem.productId(),
                    originalItem.productDescription(), 1,
                    originalItem.unitSellingPriceMinor(),
                    originalItem.taxRateBasisPoints(), 0);
                check(addedAfterVoid.success &&
                          credits.issueCreditNote(afterLifecycleVoid.value).success,
                      QStringLiteral("voided quantity can be credited again"));
            } else {
                check(false, QStringLiteral("post-void draft creation"));
            }
        }

        const auto concurrentSale = trades.postSale(
            QStringLiteral("S-TASK33-CONCURRENT"),
            workflowCustomer.value,
            workflowUser.value,
            QStringLiteral("2026-12-28"),
            {{workflowProduct.value, 1, 250, 0, 0}},
            QStringLiteral("Independent credit issuance test"));
        check(concurrentSale.success,
              QStringLiteral("concurrency test sale"));
        if (concurrentSale.success) {
            const auto concurrentInvoice = employeeDocuments.issueInvoice(
                concurrentSale.value,
                QStringLiteral("INV-TASK33-CONCURRENT"),
                QStringLiteral("2026-12-28"),
                QStringLiteral("2027-01-28"),
                QStringLiteral("Concurrency test invoice"),
                workflowUser.value);
            check(concurrentInvoice.success,
                  QStringLiteral("concurrency test invoice"));
            if (concurrentInvoice.success) {
                const auto concurrentItems =
                    invoices.findItemsByInvoiceId(concurrentInvoice.value);
                check(concurrentItems.success &&
                          concurrentItems.value.size() == 1,
                      QStringLiteral("concurrency test invoice item"));
                if (concurrentItems.success &&
                    concurrentItems.value.size() == 1) {
                    verifyIndependentCreditIssuance(
                        fixture.databasePath(),
                        concurrentInvoice.value,
                        concurrentItems.value.front().id(),
                        workflowCustomer.value,
                        workflowAdmin.value,
                        workflowProduct.value,
                        concurrentItems.value.front().productDescription(),
                        concurrentItems.value.front().unitSellingPriceMinor());
                }
            }
        }

        const auto salePayment = employeeDocuments.recordPayment(
            sale.value, 0, QStringLiteral("PAY-TASK30-3-SALE"),
            550, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
            QStringLiteral("Sale payment"), workflowUser.value);
        check(salePayment.success,
              QStringLiteral("sale payment creation"));
        PaymentRepository payments;
        const auto salePaymentRecord = payments.findById(salePayment.value);
        check(salePayment.success &&
                  salePaymentRecord.success &&
                  salePaymentRecord.value.saleId() == sale.value &&
                  salePaymentRecord.value.purchaseId() == 0 &&
                  salePaymentRecord.value.amountMinor() == 550,
              QStringLiteral("sale payment persistence"));
        check(!employeeDocuments.recordPayment(
                  999999, 0, QStringLiteral("PAY-TASK30-3-MISSING-SALE"),
                  100, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
                  QStringLiteral("Missing sale"), workflowUser.value).success,
              QStringLiteral("payment missing sale rejected"));
        check(!employeeDocuments.recordPayment(
                  0, 0, QStringLiteral("PAY-TASK30-3-NO-PARENT"),
                  100, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
                  QStringLiteral("No parent"), workflowUser.value).success,
              QStringLiteral("payment without parent rejected"));
        check(!employeeDocuments.recordPayment(
                  sale.value, 0, QStringLiteral("PAY-TASK30-3-ZERO"),
                  0, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
                  QStringLiteral("Zero"), workflowUser.value).success,
              QStringLiteral("zero payment rejected"));
        check(!employeeDocuments.recordPayment(
                  sale.value, 0, QStringLiteral("PAY-TASK30-3-OVER"),
                  551, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
                  QStringLiteral("Overpayment"), workflowUser.value).success,
              QStringLiteral("sale overpayment rejected"));

        const auto purchase = adminTrades.receivePurchase(
            QStringLiteral("P-TASK30-3"),
            workflowSupplier.value, workflowAdmin.value,
            QStringLiteral("2026-12-26"),
            {{workflowProduct.value, 4, 100, 0, 0}},
            QStringLiteral("Task30.3 purchase"));
        check(purchase.success,
              QStringLiteral("workflow received purchase creation"));
        const auto purchasePayment = documents.recordPayment(
            0, purchase.value, QStringLiteral("PAY-TASK30-3-PURCHASE"),
            400, QStringLiteral("BANK_TRANSFER"), QStringLiteral("2026-12-26"),
            QStringLiteral("Purchase payment"), workflowAdmin.value);
        check(purchasePayment.success,
              QStringLiteral("purchase payment creation"));
        const int refundsBeforeUnauthorizedAttempt =
            scalar(QStringLiteral("SELECT COUNT(*) FROM refunds"));
        check(!employeeDocuments.recordPayment(
                  0, purchase.value, QStringLiteral("PAY-TASK34-EMPLOYEE"),
                  100, QStringLiteral("CASH"), QStringLiteral("2026-12-26"),
                  QStringLiteral("Employee purchase payment"),
                  workflowUser.value).success,
              QStringLiteral("employee cannot record purchase payment"));
        check(!employeeDocuments.recordRefund(
                  salePayment.value, QStringLiteral("REF-TASK34-EMPLOYEE"),
                  50, QStringLiteral("CASH"), QStringLiteral("Employee refund"),
                  QStringLiteral("2026-12-27"), workflowUser.value).success,
              QStringLiteral("employee cannot record refund"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM refunds")) ==
                  refundsBeforeUnauthorizedAttempt,
              QStringLiteral("unauthorized refund creates no record"));
        const auto purchasePaymentRecord = payments.findById(purchasePayment.value);
        check(purchasePayment.success &&
                  purchasePaymentRecord.success &&
                  purchasePaymentRecord.value.purchaseId() == purchase.value &&
                  purchasePaymentRecord.value.saleId() == 0,
              QStringLiteral("purchase payment persistence"));

        const auto refund = documents.recordRefund(
            salePayment.value, QStringLiteral("REF-TASK30-3-1"),
            100, QStringLiteral("CASH"), QStringLiteral("Workflow refund"),
            QStringLiteral("2026-12-27"), workflowAdmin.value);
        check(refund.success,
              QStringLiteral("refund creation"));
        RefundRepository refunds;
        const auto refundRecord = refunds.findById(refund.value);
        check(refund.success &&
                  refundRecord.success &&
                  refundRecord.value.originalPaymentId() == salePayment.value &&
                  refundRecord.value.amountMinor() == 100,
              QStringLiteral("refund payment relationship and persistence"));
        check(!documents.recordRefund(
                  salePayment.value, QStringLiteral("REF-TASK30-3-EXCESS"),
                  451, QStringLiteral("CASH"), QStringLiteral("Excess refund"),
                  QStringLiteral("2026-12-27"), workflowAdmin.value).success,
              QStringLiteral("refund exceeding payment balance rejected"));
        check(!documents.recordRefund(
                  999999, QStringLiteral("REF-TASK30-3-MISSING"),
                  100, QStringLiteral("CASH"), QStringLiteral("Missing payment"),
                  QStringLiteral("2026-12-27"), workflowAdmin.value).success,
              QStringLiteral("refund missing payment rejected"));
        check(refunds.findByPaymentId(salePayment.value).success &&
                  refunds.findByPaymentId(salePayment.value).value.size() == 1,
              QStringLiteral("refund lookup by payment"));

        ReturnService returns(employeeAuthorization);
        const auto saleItemsForReturn = sales.findItemsBySaleId(sale.value);
        const auto salesReturn = returns.complete(
            false, sale.value, workflowUser.value,
            QStringLiteral("SR-TASK30-3"), QStringLiteral("2026-12-27"),
            QStringLiteral("Workflow sales return"),
            {{saleItemsForReturn.value.front().id(), 1}});
        check(salesReturn.success,
              QStringLiteral("sales return workflow"));
        SalesReturnRepository salesReturns;
        const auto salesReturnItems =
            salesReturns.findItemsByReturnId(salesReturn.value);
        check(salesReturn.success &&
                  salesReturnItems.success &&
                  salesReturnItems.value.size() == 1 &&
                  salesReturnItems.value.front().quantity() == 1,
              QStringLiteral("sales return item persistence"));
        check(!returns.complete(
                  false, sale.value, workflowUser.value,
                  QStringLiteral("SR-TASK30-3-EXCESS"),
                  QStringLiteral("2026-12-27"),
                  QStringLiteral("Excess sales return"),
                  {{saleItemsForReturn.value.front().id(), 2}}).success,
              QStringLiteral("sales return excess quantity rejected"));

        PurchaseRepository workflowPurchases;
        const auto purchaseItems =
            workflowPurchases.findItemsByPurchaseId(purchase.value);
        const bool purchaseItemsReady =
            purchaseItems.success && !purchaseItems.value.empty();
        check(purchaseItemsReady,
              QStringLiteral("workflow purchase item retrieval"));
        RepositoryResult<int> purchaseReturn;
        if (purchaseItemsReady) {
        const int purchaseReturnsBeforeUnauthorizedAttempt =
            scalar(QStringLiteral("SELECT COUNT(*) FROM purchase_returns"));
        check(!returns.complete(
                  true, purchase.value, workflowUser.value,
                  QStringLiteral("PR-TASK34-EMPLOYEE"),
                  QStringLiteral("2026-12-27"),
                  QStringLiteral("Employee purchase return"),
                  {{purchaseItems.value.front().id(), 1}}).success,
              QStringLiteral("employee cannot complete purchase return"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM purchase_returns")) ==
                  purchaseReturnsBeforeUnauthorizedAttempt,
              QStringLiteral("unauthorized purchase return creates no record"));
        ReturnService adminReturns(creditAuthorization);
        purchaseReturn = adminReturns.complete(
            true, purchase.value, workflowAdmin.value,
            QStringLiteral("PR-TASK30-3"), QStringLiteral("2026-12-27"),
            QStringLiteral("Workflow purchase return"),
            {{purchaseItems.value.front().id(), 1}});
        check(purchaseReturn.success,
              QStringLiteral("purchase return workflow"));
        PurchaseReturnRepository purchaseReturns;
        const auto purchaseReturnItems =
            purchaseReturns.findItemsByReturnId(purchaseReturn.value);
        check(purchaseReturn.success &&
                  purchaseReturnItems.success &&
                  purchaseReturnItems.value.size() == 1 &&
                  purchaseReturnItems.value.front().quantity() == 1,
              QStringLiteral("purchase return item persistence"));
        check(!adminReturns.complete(
                  true, purchase.value, workflowAdmin.value,
                  QStringLiteral("PR-TASK30-3-EXCESS"),
                  QStringLiteral("2026-12-27"),
                  QStringLiteral("Excess purchase return"),
                  {{purchaseItems.value.front().id(), 5}}).success,
              QStringLiteral("purchase return excess quantity rejected"));
        }

        QSqlQuery auditFailure(fixture.connection());
        check(auditFailure.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task30_invoice_audit_failure "
                  "BEFORE INSERT ON audit_logs "
                  "WHEN NEW.entity_type='INVOICE' "
                  "BEGIN "
                  "SELECT RAISE(ABORT, 'task30 invoice audit failure'); "
                  "END")),
              QStringLiteral("invoice audit failure trigger"));
        const auto auditSale = trades.postSale(
            QStringLiteral("S-TASK30-3-AUDIT-FAIL"),
            workflowCustomer.value, workflowUser.value,
            QStringLiteral("2026-12-26"),
            {{workflowProduct.value, 1, 250, 0, 0}},
            QStringLiteral("Audit rollback sale"));
        const int invoiceCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM invoices "
                "WHERE invoice_number LIKE 'INV-TASK30-3-AUDIT-%';"));
        const auto failedAuditInvoice = employeeDocuments.issueInvoice(
            auditSale.value, QStringLiteral("INV-TASK30-3-AUDIT-FAIL"),
            QStringLiteral("2026-12-26"), QStringLiteral("2027-01-26"),
            QStringLiteral("Audit failure invoice"), workflowUser.value);
        check(!failedAuditInvoice.success,
              QStringLiteral("invoice audit failure rejected"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM invoices "
                  "WHERE invoice_number LIKE 'INV-TASK30-3-AUDIT-%';")) ==
                  invoiceCountBefore,
              QStringLiteral("invoice audit failure rollback"));
        auditFailure.exec(QStringLiteral(
            "DROP TRIGGER task30_invoice_audit_failure"));

        InventoryRepository inventory;
        const int inventoryInitialStock =
            inventory.getStockByProductId(workflowProduct.value).success
                ? inventory.getStockByProductId(workflowProduct.value).value
                : -1;
        check(inventoryInitialStock >= 0,
              QStringLiteral("inventory initial stock retrieval"));

        const auto adjustmentIncrease =
            inventory.requestStockAdjustment(
                workflowProduct.value, 5,
                QStringLiteral("Task30.4 stock increase"),
                workflowUser.value, 5);
        check(adjustmentIncrease.success,
              QStringLiteral("inventory stock increase adjustment"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).success &&
                  inventory.getStockByProductId(
                      workflowProduct.value).value ==
                      inventoryInitialStock + 5,
              QStringLiteral("inventory stock increase persistence"));
        const auto increaseMovements =
            inventory.findMovementsBySource(
                QStringLiteral("STOCK_ADJUSTMENT"),
                adjustmentIncrease.value);
        check(adjustmentIncrease.success &&
                  increaseMovements.success &&
                  increaseMovements.value.size() == 1 &&
                  increaseMovements.value.front().quantityChange() == 5,
              QStringLiteral("inventory increase movement persistence"));

        const auto adjustmentDecrease =
            inventory.requestStockAdjustment(
                workflowProduct.value, -3,
                QStringLiteral("Task30.4 stock decrease"),
                workflowUser.value, 5);
        check(adjustmentDecrease.success,
              QStringLiteral("inventory stock decrease adjustment"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).success &&
                  inventory.getStockByProductId(
                      workflowProduct.value).value ==
                      inventoryInitialStock + 2,
              QStringLiteral("inventory stock decrease persistence"));
        const auto decreaseMovements =
            inventory.findMovementsBySource(
                QStringLiteral("STOCK_ADJUSTMENT"),
                adjustmentDecrease.value);
        check(adjustmentDecrease.success &&
                  decreaseMovements.success &&
                  decreaseMovements.value.size() == 1 &&
                  decreaseMovements.value.front().quantityChange() == -3,
              QStringLiteral("inventory decrease movement persistence"));

        check(!inventory.requestStockAdjustment(
                  999999, 1, QStringLiteral("Missing product"),
                  workflowUser.value, 5).success,
              QStringLiteral("inventory adjustment missing product rejected"));
        check(!inventory.requestStockAdjustment(
                  workflowProduct.value, 0, QStringLiteral("Zero adjustment"),
                  workflowUser.value, 5).success,
              QStringLiteral("inventory zero adjustment rejected"));
        check(!inventory.requestStockAdjustment(
                  workflowProduct.value,
                  -inventory.getStockByProductId(workflowProduct.value).value - 1,
                  QStringLiteral("Negative stock"),
                  workflowUser.value, 100).success,
              QStringLiteral("inventory negative stock adjustment rejected"));

        const auto reconciliation =
            inventory.reconcileAllStock();
        check(reconciliation.success,
              QStringLiteral("inventory reconciliation execution"));
        check(reconciliation.success && reconciliation.value,
              QStringLiteral("inventory reconciliation consistency"));

        const auto purchaseMovements =
            inventory.findMovementsBySource(
                QStringLiteral("PURCHASE"), purchase.value);
        check(purchase.success &&
                  purchaseMovements.success &&
                  !purchaseMovements.value.empty(),
              QStringLiteral("purchase inventory movement persistence"));
        const auto saleMovements =
            inventory.findMovementsBySource(
                QStringLiteral("SALE"), sale.value);
        check(sale.success &&
                  saleMovements.success &&
                  !saleMovements.value.empty(),
              QStringLiteral("sale inventory movement persistence"));
        const auto salesReturnMovements =
            inventory.findMovementsBySource(
                QStringLiteral("SALES_RETURN"), salesReturn.value);
        check(salesReturn.success &&
                  salesReturnMovements.success &&
                  !salesReturnMovements.value.empty(),
              QStringLiteral("sales return inventory movement persistence"));
        const auto purchaseReturnMovements =
            inventory.findMovementsBySource(
                QStringLiteral("PURCHASE_RETURN"), purchaseReturn.value);
        check(purchaseReturn.success &&
                  purchaseReturnMovements.success &&
                  !purchaseReturnMovements.value.empty(),
              QStringLiteral("purchase return inventory movement persistence"));

        QSqlQuery directStock(fixture.connection());
        const int directStockBefore =
            inventory.getStockByProductId(workflowProduct.value).value;
        check(!directStock.exec(QStringLiteral(
                  "UPDATE products SET stock_quantity=stock_quantity+1 "
                  "WHERE id=") + QString::number(workflowProduct.value)),
              QStringLiteral("direct stock update trigger rejected"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).success &&
                  inventory.getStockByProductId(
                      workflowProduct.value).value == directStockBefore,
              QStringLiteral("direct stock update left stock unchanged"));

        QSqlQuery invalidMovement(fixture.connection());
        check(!invalidMovement.exec(
                  QStringLiteral(
                      "INSERT INTO inventory_movements("
                      "product_id,movement_type,direction,quantity,"
                      "quantity_change,quantity_before,quantity_after,"
                      "source_type,source_id,source_item_id,source_key,"
                      "movement_date,reason"
                      ") VALUES(") +
                  QString::number(workflowProduct.value) +
                  QStringLiteral(
                      ",'STOCK_ADJUSTMENT_IN','IN',0,"
                      "0,0,0,'STOCK_ADJUSTMENT',0,0,"
                      "'TASK30.4.INVALID','2026-12-26','Invalid movement');")),
              QStringLiteral("invalid inventory movement rejected"));
        check(!QSqlDatabase::database(
                  QStringLiteral("smartstock"), false).isValid() == false,
              QStringLiteral("inventory trigger database remains open"));

        QSqlQuery movementCountQuery(fixture.connection());
        check(movementCountQuery.exec(
                  QStringLiteral("SELECT COUNT(*) FROM inventory_movements "
                                 "WHERE source_key='TASK30.4.INVALID';")) &&
                  movementCountQuery.next() &&
                  movementCountQuery.value(0).toInt() == 0,
              QStringLiteral("invalid movement left no record"));

        const auto movementList =
            inventory.findMovementsByProductId(workflowProduct.value);
        if (movementList.success && !movementList.value.empty()) {
            QSqlQuery appendMovement(fixture.connection());
            const int movementId = movementList.value.front().id();
            check(!appendMovement.exec(
                      QStringLiteral("UPDATE inventory_movements "
                                     "SET reason='Changed' WHERE id=") +
                      QString::number(movementId)),
                  QStringLiteral("inventory movement update rejected"));
            check(!appendMovement.exec(
                      QStringLiteral("DELETE FROM inventory_movements "
                                     "WHERE id=") +
                      QString::number(movementId)),
                  QStringLiteral("inventory movement deletion rejected"));
        } else {
            check(false,
                  QStringLiteral("inventory movement append-only fixture"));
        }

        AuditLogRepository auditLogs;
        const auto auditCreate = auditLogs.createAuditLog(
            workflowUser.value,
            QStringLiteral("TASK30.4.AUDIT"),
            QStringLiteral("INVENTORY_TEST"),
            workflowProduct.value,
            QStringLiteral(""),
            QStringLiteral(""),
            QStringLiteral("Task30.4 audit entry"));
        check(auditCreate.success,
              QStringLiteral("audit log insertion"));
        const auto auditById = auditLogs.findById(auditCreate.value);
        check(auditCreate.success &&
                  auditById.success &&
                  auditById.value.action() == QStringLiteral("TASK30.4.AUDIT") &&
                  auditById.value.entityType() == QStringLiteral("INVENTORY_TEST") &&
                  auditById.value.entityId() == workflowProduct.value &&
                  auditById.value.userId() == workflowUser.value,
              QStringLiteral("audit retrieval and actor/entity persistence"));
        check(!auditLogs.createAuditLog(
                  workflowUser.value,
                  QStringLiteral("TASK30.4.SENSITIVE"),
                  QStringLiteral("INVENTORY_TEST"),
                  workflowProduct.value,
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("contains password")).success,
              QStringLiteral("audit sensitive content rejected"));
        check(!auditLogs.createAuditLog(
                  999999,
                  QStringLiteral("TASK30.4.MISSING_USER"),
                  QStringLiteral("INVENTORY_TEST"),
                  workflowProduct.value,
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("missing user")).success,
              QStringLiteral("audit missing actor rejected"));

        QSqlQuery appendAudit(fixture.connection());
        check(!appendAudit.exec(
                  QStringLiteral("UPDATE audit_logs "
                                 "SET action='CHANGED' "
                                 "WHERE id=") +
                  QString::number(auditCreate.value)),
              QStringLiteral("audit update trigger rejected"));
        check(!appendAudit.exec(
                  QStringLiteral("DELETE FROM audit_logs "
                                 "WHERE id=") +
                  QString::number(auditCreate.value)),
              QStringLiteral("audit delete trigger rejected"));
        const auto auditAfterAppend =
            auditLogs.findById(auditCreate.value);
        check(auditCreate.success &&
                  auditAfterAppend.success &&
                  auditAfterAppend.value.action() ==
                      QStringLiteral("TASK30.4.AUDIT"),
              QStringLiteral("audit append-only record preserved"));

        AuditRepository auditBusiness;
        check(auditBusiness.append(
                  workflowUser.value,
                  QStringLiteral("TASK30.4.BUSINESS"),
                  QStringLiteral("INVENTORY_TEST"),
                  workflowProduct.value,
                  QStringLiteral("Task30.4 business audit")).success,
              QStringLiteral("AuditRepository business insertion"));
        const auto auditBusinessRecords =
            auditLogs.findByAction(QStringLiteral("TASK30.4.BUSINESS"));
        check(auditBusinessRecords.success &&
                  auditBusinessRecords.value.size() == 1,
              QStringLiteral("AuditRepository business retrieval"));

        QSqlQuery saleMovementFailure(fixture.connection());
        check(saleMovementFailure.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task30_sale_movement_failure "
                  "BEFORE INSERT ON inventory_movements "
                  "WHEN NEW.movement_type='SALE' "
                  "BEGIN "
                  "SELECT RAISE(ABORT, 'task30 sale movement failure'); "
                  "END")),
              QStringLiteral("sale movement failure trigger"));
        const int stockBeforeFailure =
            inventory.getStockByProductId(workflowProduct.value).value;
        const int saleCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM sales "
                "WHERE reference_number='S-TASK30-4-ROLLBACK';"));
        const int movementCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM inventory_movements "
                "WHERE product_id=") +
                QString::number(workflowProduct.value));
        const int saleAuditCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE action='COMPLETE' "
                "AND entity_type='SALE';"));
        const auto failedSale = trades.postSale(
            QStringLiteral("S-TASK30-4-ROLLBACK"),
            workflowCustomer.value,
            workflowUser.value,
            QStringLiteral("2026-12-26"),
            {{workflowProduct.value, 1, 250, 0, 0}},
            QStringLiteral("Task30.4 rollback sale"));
        check(!failedSale.success,
              QStringLiteral("sale movement failure rejected"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).success &&
                  inventory.getStockByProductId(
                      workflowProduct.value).value == stockBeforeFailure,
              QStringLiteral("sale movement failure stock rollback"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM sales "
                  "WHERE reference_number='S-TASK30-4-ROLLBACK';")) ==
                  saleCountBefore,
              QStringLiteral("sale movement failure parent rollback"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM inventory_movements "
                  "WHERE product_id=") +
                  QString::number(workflowProduct.value)) ==
                  movementCountBefore,
              QStringLiteral("sale movement failure movement rollback"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs "
                  "WHERE action='COMPLETE' "
                  "AND entity_type='SALE';")) ==
                  saleAuditCountBefore,
              QStringLiteral("sale movement failure audit rollback"));
        saleMovementFailure.exec(QStringLiteral(
            "DROP TRIGGER task30_sale_movement_failure"));

        AuthorizationService& inventoryAuthorization = authorization;
        InventoryService inventoryService(
            inventoryAuthorization,
            QStringLiteral("smartstock"));

        inventoryAuthorization.clearSession();
        check(!inventoryService.requestAdjustment(
                  workflowProduct.value,
                  1,
                  QStringLiteral("Unauthenticated adjustment")).success,
              QStringLiteral("inventory unauthenticated mutation rejected"));
        check(!inventoryService.reconcileAll().success,
              QStringLiteral("inventory unauthenticated reconciliation rejected"));

        const auto inventoryEmployee =
            authorizationUsers.findById(workflowUser.value);
        check(inventoryEmployee.success &&
                  inventoryAuthorization.establishSession(
                      inventoryEmployee.value).success,
              QStringLiteral("inventory employee session established"));
        check(!inventoryService.requestAdjustment(
                  workflowProduct.value,
                  1,
                  QStringLiteral("Employee adjustment")).success,
              QStringLiteral("inventory employee adjustment denied"));
        check(!inventoryService.completeAdjustment(
                  999999).success,
              QStringLiteral("inventory employee completion denied"));
        check(inventoryService.reconcileAll().success &&
                  inventoryService.reconcileAll().value,
              QStringLiteral("inventory employee reconciliation allowed"));

        UserRepository inventoryAdminUsers;
        const auto inventoryAdminCreate =
            inventoryAdminUsers.createUser(
                QStringLiteral("Task31.2 Administrator"),
                QStringLiteral("task31.inventory.admin@example.com"),
                QStringLiteral("inventory-admin-hash"),
                QStringLiteral("inventory-admin-salt"),
                adminRole.value.id(),
                true);
        check(inventoryAdminCreate.success,
              QStringLiteral("inventory administrator actor creation"));
        const auto inventoryAdmin =
            inventoryAdminUsers.findById(inventoryAdminCreate.value);
        check(inventoryAdmin.success &&
                  inventoryAuthorization.establishSession(
                      inventoryAdmin.value).success,
              QStringLiteral("inventory administrator session established"));

        const int inventoryServiceStockBefore =
            inventory.getStockByProductId(
                workflowProduct.value).value;
        const int inventoryAuditBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs"));
        const auto inventoryAdjustment =
            inventoryService.requestAdjustment(
                workflowProduct.value,
                2,
                QStringLiteral("Task31.2 valid adjustment"),
                0);
        check(inventoryAdjustment.success,
              QStringLiteral("inventory valid administrator adjustment"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).value ==
                  inventoryServiceStockBefore + 2,
              QStringLiteral("inventory service adjustment stock persistence"));
        const auto validAdjustmentMovements =
            inventory.findMovementsBySource(
                QStringLiteral("STOCK_ADJUSTMENT"),
                inventoryAdjustment.value);
        check(validAdjustmentMovements.success &&
                  validAdjustmentMovements.value.size() == 1 &&
                  validAdjustmentMovements.value.front().quantityChange() == 2 &&
                  validAdjustmentMovements.value.front().quantityBefore() ==
                      inventoryServiceStockBefore &&
                  validAdjustmentMovements.value.front().quantityAfter() ==
                      inventoryServiceStockBefore + 2,
              QStringLiteral("inventory service adjustment movement correctness"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM audit_logs")) ==
                  inventoryAuditBefore,
              QStringLiteral("inventory adjustment does not duplicate audit records"));

        check(!inventoryService.requestAdjustment(
                  999999,
                  1,
                  QStringLiteral("Missing product")).success,
              QStringLiteral("inventory service missing product rejected"));
        check(!inventoryService.requestAdjustment(
                  workflowProduct.value,
                  0,
                  QStringLiteral("Zero adjustment")).success,
              QStringLiteral("inventory service zero adjustment rejected"));

        const int pendingStockBefore =
            inventory.getStockByProductId(
                workflowProduct.value).value;
        InventoryRepository directInventory(
            QStringLiteral("smartstock"));
        const auto pendingAdjustment =
            directInventory.requestStockAdjustment(
                workflowProduct.value,
                3,
                QStringLiteral("Task31.2 pending adjustment"),
                inventoryAdmin.value.id(),
                0,
                0);
        check(pendingAdjustment.success,
              QStringLiteral("pending inventory adjustment created"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).value ==
                  pendingStockBefore,
              QStringLiteral("pending inventory adjustment leaves stock unchanged"));
        check(inventoryService.completeAdjustment(
                  pendingAdjustment.value).success,
              QStringLiteral("inventory administrator completes pending adjustment"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).value ==
                  pendingStockBefore + 3,
              QStringLiteral("completed pending adjustment stock persistence"));
        const auto completedMovements =
            inventory.findMovementsBySource(
                QStringLiteral("STOCK_ADJUSTMENT"),
                pendingAdjustment.value);
        check(completedMovements.success &&
                  completedMovements.value.size() == 1 &&
                  completedMovements.value.front().quantityChange() == 3,
              QStringLiteral("completed pending adjustment movement persistence"));
        check(!inventoryService.completeAdjustment(
                  999999).success,
              QStringLiteral("inventory service missing completion rejected"));

        const int triggerStockBefore =
            inventory.getStockByProductId(
                workflowProduct.value).value;
        const int triggerRequestCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM stock_adjustment_requests"));
        const int triggerMovementCountBefore =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM inventory_movements "
                "WHERE product_id=") +
                QString::number(workflowProduct.value));
        QSqlQuery inventoryFailure(fixture.connection());
        check(inventoryFailure.exec(QStringLiteral(
                  "CREATE TEMP TRIGGER task31_inventory_movement_failure "
                  "BEFORE INSERT ON inventory_movements "
                  "WHEN NEW.movement_type LIKE 'STOCK_ADJUSTMENT%' "
                  "BEGIN "
                  "SELECT RAISE(ABORT, 'task31 inventory movement failure'); "
                  "END")),
              QStringLiteral("inventory service failure trigger created"));
        const auto failedAdjustment =
            inventoryService.requestAdjustment(
                workflowProduct.value,
                4,
                QStringLiteral("Task31.2 rollback adjustment"),
                0);
        check(!failedAdjustment.success,
              QStringLiteral("inventory service movement failure rejected"));
        check(inventory.getStockByProductId(
                  workflowProduct.value).value ==
                  triggerStockBefore,
              QStringLiteral("inventory service failure stock rollback"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM stock_adjustment_requests")) ==
                  triggerRequestCountBefore,
              QStringLiteral("inventory service failure request rollback"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM inventory_movements "
                  "WHERE product_id=") +
                  QString::number(workflowProduct.value)) ==
                  triggerMovementCountBefore,
              QStringLiteral("inventory service failure movement rollback"));
        inventoryFailure.exec(QStringLiteral(
            "DROP TRIGGER task31_inventory_movement_failure"));

        check(inventoryService.reconcileProduct(
                  workflowProduct.value).success &&
                  inventoryService.reconcileProduct(
                      workflowProduct.value).value,
              QStringLiteral("inventory service product reconciliation"));
        check(inventoryService.reconcileAll().success &&
                  inventoryService.reconcileAll().value,
              QStringLiteral("inventory service full reconciliation"));

        inventoryAuthorization.clearSession();
        check(!inventoryService.requestAdjustment(
                  workflowProduct.value,
                  1,
                  QStringLiteral("Logout adjustment")).success,
              QStringLiteral("inventory service logout mutation denied"));

        CatalogService catalog(inventoryAuthorization);
        PartyService parties(inventoryAuthorization);

        check(!catalog.createCategory(
                  QStringLiteral("Task31.3 Unauthenticated Category"),
                  QStringLiteral("Unauthorized")).success,
              QStringLiteral("catalog unauthenticated category creation denied"));
        check(!parties.createCustomer(
                  QStringLiteral("Task31.3 Unauthenticated Customer"),
                  QStringLiteral("unauthenticated@example.com"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("party unauthenticated customer creation denied"));

        const auto catalogEmployee =
            authorizationUsers.findById(workflowUser.value);
        check(catalogEmployee.success &&
                  inventoryAuthorization.establishSession(
                      catalogEmployee.value).success,
              QStringLiteral("catalog employee session established"));
        check(!catalog.createCategory(
                  QStringLiteral("Task31.3 Employee Category"),
                  QStringLiteral("Employee denied")).success,
              QStringLiteral("catalog employee category creation denied"));
        check(!parties.createSupplier(
                  QStringLiteral("Task31.3 Employee Supplier"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("party employee supplier creation denied"));

        const auto catalogAdmin =
            inventoryAuthorization.establishSession(
                inventoryAdmin.value);
        check(catalogAdmin.success,
              QStringLiteral("catalog administrator session established"));

        const auto catalogCategory = catalog.createCategory(
            QStringLiteral("Task31.3 Category"),
            QStringLiteral("Catalog category"),
            true);
        check(catalogCategory.success,
              QStringLiteral("catalog category creation"));
        CategoryRepository catalogCategories;
        const auto catalogCategoryRecord =
            catalogCategories.findById(catalogCategory.value);
        check(catalogCategory.success &&
                  catalogCategoryRecord.success &&
                  catalogCategoryRecord.value.name() ==
                      QStringLiteral("Task31.3 Category"),
              QStringLiteral("catalog category persistence"));
        check(catalog.updateCategory(
                  catalogCategory.value,
                  QStringLiteral("Task31.3 Updated Category"),
                  QStringLiteral("Updated catalog category"),
                  false).success,
              QStringLiteral("catalog category update"));
        const auto updatedCatalogCategory =
            catalogCategories.findById(catalogCategory.value);
        check(updatedCatalogCategory.success &&
                  updatedCatalogCategory.value.name() ==
                      QStringLiteral("Task31.3 Updated Category") &&
                  !updatedCatalogCategory.value.isActive(),
              QStringLiteral("catalog category update persistence"));

        const auto catalogProduct = catalog.createProduct(
            QStringLiteral("TASK31-CATALOG"),
            QStringLiteral("BAR-TASK31-CATALOG"),
            QStringLiteral("Task31.3 Product"),
            QStringLiteral("Catalog product"),
            catalogCategory.value,
            125,
            275,
            10,
            4,
            true);
        check(catalogProduct.success,
              QStringLiteral("catalog product creation"));
        ProductRepository catalogProducts;
        const auto catalogProductRecord =
            catalogProducts.findById(catalogProduct.value);
        check(catalogProduct.success &&
                  catalogProductRecord.success &&
                  catalogProductRecord.value.sku() ==
                      QStringLiteral("TASK31-CATALOG") &&
                  catalogProductRecord.value.categoryId() ==
                      catalogCategory.value,
              QStringLiteral("catalog product persistence"));
        check(catalog.updateProduct(
                  catalogProduct.value,
                  QStringLiteral("TASK31-CATALOG-UPD"),
                  QStringLiteral("BAR-TASK31-CATALOG-UPD"),
                  QStringLiteral("Task31.3 Updated Product"),
                  QStringLiteral("Updated catalog product"),
                  catalogCategory.value,
                  150,
                  300,
                  6,
                  false).success,
              QStringLiteral("catalog product update"));
        const auto updatedCatalogProduct =
            catalogProducts.findById(catalogProduct.value);
        check(updatedCatalogProduct.success &&
                  updatedCatalogProduct.value.sku() ==
                      QStringLiteral("TASK31-CATALOG-UPD") &&
                  !updatedCatalogProduct.value.isActive(),
              QStringLiteral("catalog product update persistence"));

        check(!catalog.createCategory(
                  QStringLiteral(""),
                  QStringLiteral("Invalid category")).success,
              QStringLiteral("catalog invalid category rejected"));
        check(!catalog.createProduct(
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  catalogCategory.value,
                  -1,
                  -1,
                  -1,
                  -1).success,
              QStringLiteral("catalog invalid product rejected"));
        check(!catalog.createProduct(
                  QStringLiteral("TASK31-MISSING-CATEGORY"),
                  QStringLiteral(""),
                  QStringLiteral("Missing Category"),
                  QStringLiteral(""),
                  999999,
                  100,
                  200,
                  0,
                  1).success,
              QStringLiteral("catalog missing category rejected"));

        const auto partySupplier = parties.createSupplier(
            QStringLiteral("Task31.3 Supplier"),
            QStringLiteral("Party Contact"),
            QStringLiteral("task31.supplier@example.com"),
            QStringLiteral("313131"),
            QStringLiteral("Party Address"),
            QStringLiteral("TASK31-SUP"),
            QStringLiteral("Party service supplier"),
            true);
        check(partySupplier.success,
              QStringLiteral("party supplier creation"));
        SupplierRepository partySuppliers;
        const auto partySupplierRecord =
            partySuppliers.findById(partySupplier.value);
        check(partySupplier.success &&
                  partySupplierRecord.success &&
                  partySupplierRecord.value.name() ==
                      QStringLiteral("Task31.3 Supplier"),
              QStringLiteral("party supplier persistence"));
        check(parties.updateSupplier(
                  partySupplier.value,
                  QStringLiteral("Task31.3 Updated Supplier"),
                  QStringLiteral("Updated Contact"),
                  QStringLiteral("updated.task31.supplier@example.com"),
                  QStringLiteral("313132"),
                  QStringLiteral("Updated Address"),
                  QStringLiteral("TASK31-SUP-UPD"),
                  QStringLiteral("Updated supplier"),
                  false).success,
              QStringLiteral("party supplier update"));
        const auto updatedPartySupplier =
            partySuppliers.findById(partySupplier.value);
        check(updatedPartySupplier.success &&
                  updatedPartySupplier.value.name() ==
                      QStringLiteral("Task31.3 Updated Supplier") &&
                  !updatedPartySupplier.value.isActive(),
              QStringLiteral("party supplier update persistence"));

        const auto partyCustomer = parties.createCustomer(
            QStringLiteral("Task31.3 Customer"),
            QStringLiteral("task31.customer@example.com"),
            QStringLiteral("313133"),
            QStringLiteral("Customer Address"),
            QStringLiteral("TASK31-CUST"),
            QStringLiteral("Party service customer"),
            true);
        check(partyCustomer.success,
              QStringLiteral("party customer creation"));
        CustomerRepository partyCustomers;
        const auto partyCustomerRecord =
            partyCustomers.findById(partyCustomer.value);
        check(partyCustomer.success &&
                  partyCustomerRecord.success &&
                  partyCustomerRecord.value.name() ==
                      QStringLiteral("Task31.3 Customer"),
              QStringLiteral("party customer persistence"));
        check(parties.updateCustomer(
                  partyCustomer.value,
                  QStringLiteral("Task31.3 Updated Customer"),
                  QStringLiteral("updated.task31.customer@example.com"),
                  QStringLiteral("313134"),
                  QStringLiteral("Updated Address"),
                  QStringLiteral("TASK31-CUST-UPD"),
                  QStringLiteral("Updated customer"),
                  false).success,
              QStringLiteral("party customer update"));
        const auto updatedPartyCustomer =
            partyCustomers.findById(partyCustomer.value);
        check(updatedPartyCustomer.success &&
                  updatedPartyCustomer.value.name() ==
                      QStringLiteral("Task31.3 Updated Customer") &&
                  !updatedPartyCustomer.value.isActive(),
              QStringLiteral("party customer update persistence"));

        check(!parties.createSupplier(
                  QStringLiteral("Invalid Party Supplier"),
                  QStringLiteral(""),
                  QStringLiteral("invalid-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("party invalid supplier email rejected"));
        check(!parties.createCustomer(
                  QStringLiteral(""),
                  QStringLiteral("invalid-email"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("party invalid customer data rejected"));

        inventoryAuthorization.clearSession();
        check(!catalog.createCategory(
                  QStringLiteral("Task31.3 Logout Category"),
                  QStringLiteral("Denied")).success,
              QStringLiteral("catalog logout mutation denied"));
        check(!parties.createCustomer(
                  QStringLiteral("Task31.3 Logout Customer"),
                  QStringLiteral("logout@example.com"),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("")).success,
              QStringLiteral("party logout mutation denied"));

        AuthorizationService settingsAuthorization;
        const auto settingsAdminLogin = firstAdministratorLogin;
        check(settingsAdminLogin.success &&
                  settingsAuthorization.establishSession(
                      settingsAdminLogin.value).success,
              QStringLiteral("settings administrator session"));

        ApplicationSettingsService settings(settingsAuthorization);
        check(settings.createSetting(
                  QStringLiteral("task31.5.string"),
                  QStringLiteral("enabled"),
                  QStringLiteral("STRING"),
                  QStringLiteral("Task31.5 setting")).success,
              QStringLiteral("settings create"));
        check(settings.upsertSetting(
                  QStringLiteral("task31.5.string"),
                  QStringLiteral("disabled"),
                  QStringLiteral("STRING"),
                  QStringLiteral("Updated Task31.5 setting")).success,
              QStringLiteral("settings upsert"));
        const auto settingRecord =
            settings.getSetting(QStringLiteral("task31.5.string"));
        check(settingRecord.success &&
                  settingRecord.value.value() == QStringLiteral("disabled") &&
                  settingRecord.value.valueType() == QStringLiteral("STRING") &&
                  settingRecord.value.updatedBy() ==
                      settingsAdminLogin.value.id(),
              QStringLiteral("settings persistence and actor attribution"));
        check(settings.updateSetting(
                  QStringLiteral("task31.5.string"),
                  QStringLiteral("enabled"),
                  QStringLiteral("STRING"),
                  QStringLiteral("Final Task31.5 setting")).success,
              QStringLiteral("settings update"));
        check(settings.getAllSettings().success &&
                  settings.getAllSettings().value.size() >= 1,
              QStringLiteral("settings list retrieval"));
        check(!settings.upsertSetting(
                  QStringLiteral("task31.5.invalid"),
                  QStringLiteral("not-an-integer"),
                  QStringLiteral("INTEGER"),
                  QStringLiteral("Invalid setting")).success,
              QStringLiteral("settings invalid INTEGER rejected"));
        check(!settings.upsertSetting(
                  QStringLiteral("task31.5.invalid-json"),
                  QStringLiteral("{bad"),
                  QStringLiteral("JSON"),
                  QStringLiteral("Invalid JSON")).success,
              QStringLiteral("settings invalid JSON rejected"));

        settingsAuthorization.clearSession();
        check(!settings.createSetting(
                  QStringLiteral("task31.5.logout"),
                  QStringLiteral("denied"),
                  QStringLiteral("STRING"),
                  QStringLiteral("Logout setting")).success,
              QStringLiteral("settings logout mutation denied"));

        check(settingsAuthorization.establishSession(
                  settingsAdminLogin.value).success,
              QStringLiteral("settings administrator reestablished"));

        AuditService audits(settingsAuthorization);
        const int auditCountBefore =
            scalar(QStringLiteral("SELECT COUNT(*) FROM audit_logs"));
        const auto auditEvent =
            audits.recordEvent(
                QStringLiteral("TASK31.5.TEST"),
                QStringLiteral("SETTINGS"),
                0,
                QStringLiteral(""),
                QStringLiteral("enabled"),
                QStringLiteral("Task31.5 audit event"));
        check(auditEvent.success,
              QStringLiteral("audit service event recording"));
        const auto auditHistory = audits.findAll();
        check(auditHistory.success &&
                  scalar(QStringLiteral("SELECT COUNT(*) FROM audit_logs")) ==
                      auditCountBefore + 1,
              QStringLiteral("audit service history and no duplicate event"));
        const auto auditByAction =
            audits.findByAction(QStringLiteral("TASK31.5.TEST"));
        check(auditByAction.success &&
                  auditByAction.value.size() == 1 &&
                  auditByAction.value.front().userId() ==
                      settingsAdminLogin.value.id(),
              QStringLiteral("audit actor attribution and action filter"));
        const auto auditByEntity =
            audits.findByEntity(QStringLiteral("SETTINGS"), 0);
        check(auditByEntity.success &&
                  auditByEntity.value.size() >= 1,
              QStringLiteral("audit entity filter"));
        const auto auditByUser =
            audits.findByUser(settingsAdminLogin.value.id());
        check(auditByUser.success &&
                  auditByUser.value.size() >= 1,
              QStringLiteral("audit user filter"));
        const auto auditByDate =
            audits.findByDateRange(
                QStringLiteral("2020-01-01"),
                QStringLiteral("2099-12-31"));
        check(auditByDate.success &&
                  auditByDate.value.size() >= 1,
              QStringLiteral("audit date range filter"));

        QSqlQuery auditAppend(fixture.connection());
        check(!auditAppend.exec(
                  QStringLiteral("UPDATE audit_logs "
                                 "SET action='CHANGED' "
                                 "WHERE id=") +
                  QString::number(auditEvent.value)),
              QStringLiteral("audit service update trigger rejected"));
        check(!auditAppend.exec(
                  QStringLiteral("DELETE FROM audit_logs "
                                 "WHERE id=") +
                  QString::number(auditEvent.value)),
              QStringLiteral("audit service delete trigger rejected"));
        const auto preservedAudit =
            AuditLogRepository().findById(auditEvent.value);
        check(preservedAudit.success &&
                  preservedAudit.value.action() ==
                      QStringLiteral("TASK31.5.TEST"),
              QStringLiteral("audit append-only record preserved"));

        settingsAuthorization.clearSession();
        check(!audits.findAll().success,
              QStringLiteral("audit history logout access denied"));
        check(!audits.recordEvent(
                  QStringLiteral("TASK31.5.UNAUTHORIZED"),
                  QStringLiteral("SETTINGS"),
                  0,
                  QStringLiteral(""),
                  QStringLiteral(""),
                  QStringLiteral("Unauthorized audit")).success,
              QStringLiteral("audit unauthenticated recording denied"));

        std::vector<Migration> registered = integrationMigrations();
        check(registered.size() == 18,
              QStringLiteral("migration registration count 18"));
        std::vector<int> migrationVersions;
        for (const Migration& migration : registered) {
            migrationVersions.push_back(migration.version);
        }
        std::sort(migrationVersions.begin(), migrationVersions.end());
        bool migrationVersionsValid = true;
        for (std::size_t i = 0; i < migrationVersions.size(); ++i) {
            if (migrationVersions[i] != static_cast<int>(i + 1)) {
                migrationVersionsValid = false;
            }
        }
        check(migrationVersionsValid,
              QStringLiteral("migration versions ordered 1 through 18"));
        check(fixture.migrations().isMigrationApplied(12),
              QStringLiteral("migration 12 recorded"));
        check(fixture.migrations().isMigrationApplied(13),
              QStringLiteral("migration 13 recorded"));
        check(fixture.migrations().isMigrationApplied(14),
              QStringLiteral("migration 14 recorded"));
        check(fixture.migrations().isMigrationApplied(15),
              QStringLiteral("migration 15 recorded"));
        check(fixture.migrations().isMigrationApplied(16),
              QStringLiteral("migration 16 recorded"));
        check(fixture.migrations().currentVersion() == 18,
              QStringLiteral("migration current version 18"));

        const int roleCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM roles"));
        const int userCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM users"));
        const int categoryCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM categories"));
        const int productCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM products"));
        const int settingCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM application_settings"));
        const int auditCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM audit_logs"));
        const int migrationCountBeforeReplay =
            scalar(QStringLiteral("SELECT COUNT(*) FROM schema_migrations"));
        check(fixture.migrations().applyMigrations(registered),
              QStringLiteral("post-workflow migration replay succeeds"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM schema_migrations")) ==
                  migrationCountBeforeReplay &&
                  migrationCountBeforeReplay == 18,
              QStringLiteral("post-workflow replay has no duplicate migrations"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM roles")) ==
                  roleCountBeforeReplay,
              QStringLiteral("migration replay preserves roles"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM users")) ==
                  userCountBeforeReplay,
              QStringLiteral("migration replay preserves users"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM categories")) ==
                  categoryCountBeforeReplay,
              QStringLiteral("migration replay preserves categories"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM products")) ==
                  productCountBeforeReplay,
              QStringLiteral("migration replay preserves products"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM application_settings")) ==
                  settingCountBeforeReplay,
              QStringLiteral("migration replay preserves settings"));
        check(scalar(QStringLiteral("SELECT COUNT(*) FROM audit_logs")) ==
                  auditCountBeforeReplay,
              QStringLiteral("migration replay preserves audit records"));
        check(fixture.migrations().pendingMigrations(registered).empty(),
              QStringLiteral("no migrations pending after replay"));

        const Migration failureMigration{
            99,
            QStringLiteral("task30_test_failure_recovery"),
            {
                QStringLiteral(
                    "CREATE TABLE task30_migration_rollback_test("
                    "id INTEGER PRIMARY KEY);"),
                QStringLiteral(
                    "CREATE TABLE task30_migration_invalid_statement("
                    "value INTEGER NOT NULL CHECK (value > 0));"),
                QStringLiteral(
                    "INSERT INTO task30_migration_invalid_statement(value)"
                    " VALUES(0);")
            }
        };
        std::vector<Migration> failureList = registered;
        failureList.push_back(failureMigration);
        check(!fixture.migrations().applyMigrations(failureList),
              QStringLiteral("artificial migration failure detected"));
        check(!tableExists(QStringLiteral("task30_migration_rollback_test")),
              QStringLiteral("failed migration create rolled back"));
        check(!tableExists(QStringLiteral("task30_migration_invalid_statement")),
              QStringLiteral("failed migration invalid insert table rolled back"));
        check(!fixture.migrations().isMigrationApplied(99),
              QStringLiteral("failed migration not recorded"));
        check(fixture.migrations().applyMigrations(registered),
              QStringLiteral("valid migration recovery succeeds"));
        check(fixture.migrations().currentVersion() == 18,
              QStringLiteral("recovery leaves migration version 18"));

        QSqlQuery invalidUserInsert(fixture.connection());
        check(!invalidUserInsert.exec(QStringLiteral(
                  "INSERT INTO users(full_name,email,password_hash,password_salt,"
                  "role_id,is_active) VALUES("
                  "'Invalid Foreign User','invalid.fk.user@example.com',"
                  "'hash','salt',999999,1);")),
              QStringLiteral("invalid foreign-key user insert rejected"));
        QSqlQuery invalidUserUpdate(fixture.connection());
        check(!invalidUserUpdate.exec(
                  QStringLiteral("UPDATE users SET role_id=999999 WHERE id=") +
                  QString::number(workflowUser.value)),
              QStringLiteral("invalid foreign-key user update rejected"));
        QSqlQuery invalidProductInsert(fixture.connection());
        check(!invalidProductInsert.exec(QStringLiteral(
                  "INSERT INTO products(sku,name,category_id,"
                  "purchase_price_minor,selling_price_minor,"
                  "stock_quantity,low_stock_threshold,is_active) "
                  "VALUES('TASK30-ORPHAN','Orphan Product',999999,"
                  "100,200,0,0,1);")),
              QStringLiteral("invalid foreign-key product insert rejected"));
        check(!workflowCategories.deleteCategory(workflowCategory.value).success,
              QStringLiteral("category deletion rejected while product exists"));
        check(workflowCategories.findById(workflowCategory.value).success,
              QStringLiteral("referenced category remains"));
        check(!users.deleteUser(workflowUser.value).success,
              QStringLiteral("workflow user deletion rejected while referenced"));
        check(users.findById(workflowUser.value).success,
              QStringLiteral("referenced workflow user remains"));

        QSqlQuery foreignKeyCheck(fixture.connection());
        check(foreignKeyCheck.exec(QStringLiteral("PRAGMA foreign_key_check")) &&
                  !foreignKeyCheck.next(),
              QStringLiteral("foreign_key_check returns no violations"));

        const QStringList requiredTables = {
            QStringLiteral("schema_migrations"),
            QStringLiteral("roles"),
            QStringLiteral("users"),
            QStringLiteral("categories"),
            QStringLiteral("products"),
            QStringLiteral("suppliers"),
            QStringLiteral("customers"),
            QStringLiteral("purchases"),
            QStringLiteral("purchase_items"),
            QStringLiteral("sales"),
            QStringLiteral("sale_items"),
            QStringLiteral("payments"),
            QStringLiteral("refunds"),
            QStringLiteral("sales_returns"),
            QStringLiteral("sales_return_items"),
            QStringLiteral("purchase_returns"),
            QStringLiteral("purchase_return_items"),
            QStringLiteral("invoices"),
            QStringLiteral("invoice_items"),
            QStringLiteral("credit_notes"),
            QStringLiteral("credit_note_items"),
            QStringLiteral("inventory_movements"),
            QStringLiteral("stock_adjustment_requests"),
            QStringLiteral("audit_logs"),
            QStringLiteral("application_settings")
        };
        for (const QString& tableName : requiredTables) {
            check(tableExists(tableName),
                  QStringLiteral("required table available: ") + tableName);
        }

        const QStringList requiredIndexes = {
            QStringLiteral("idx_users_role_id"),
            QStringLiteral("idx_products_category_id"),
            QStringLiteral("idx_payments_sale_id"),
            QStringLiteral("idx_refunds_original_payment_id"),
            QStringLiteral("idx_invoices_sale_id"),
            QStringLiteral("idx_credit_notes_invoice_id"),
            QStringLiteral(
                "idx_credit_note_items_credit_invoice_unique"),
            QStringLiteral("idx_inventory_movements_product_id"),
            QStringLiteral("idx_audit_logs_user_id"),
            QStringLiteral("idx_application_settings_updated_by")
        };
        for (const QString& indexName : requiredIndexes) {
            QSqlQuery indexQuery(fixture.connection());
            indexQuery.prepare(QStringLiteral(
                "SELECT 1 FROM sqlite_master "
                "WHERE type='index' AND name=:name LIMIT 1;"));
            indexQuery.bindValue(QStringLiteral(":name"), indexName);
            check(indexQuery.exec() && indexQuery.next(),
                  QStringLiteral("required index available: ") + indexName);
        }

        const QStringList requiredTriggers = {
            QStringLiteral("trg_audit_logs_prevent_update"),
            QStringLiteral("trg_audit_logs_prevent_delete"),
            QStringLiteral("trg_audit_logs_sensitive_content_check"),
            QStringLiteral("trg_inventory_validate_movement"),
            QStringLiteral("trg_inventory_prevent_movement_update"),
            QStringLiteral("trg_inventory_prevent_movement_delete"),
            QStringLiteral("trg_credit_note_items_quantity_limit"),
            QStringLiteral("trg_credit_notes_require_draft_insert"),
            QStringLiteral("trg_credit_notes_validate_transition"),
            QStringLiteral("trg_credit_note_items_require_draft"),
            QStringLiteral("trg_credit_note_items_prevent_replace"),
            QStringLiteral("trg_credit_note_items_prevent_update"),
            QStringLiteral("trg_credit_note_items_prevent_delete"),
            QStringLiteral("trg_application_settings_validate_value"),
            QStringLiteral("trg_application_settings_validate_update"),
            QStringLiteral("trg_application_settings_touch_updated_at")
        };
        for (const QString& triggerName : requiredTriggers) {
            QSqlQuery triggerQuery(fixture.connection());
            triggerQuery.prepare(QStringLiteral(
                "SELECT 1 FROM sqlite_master "
                "WHERE type='trigger' AND name=:name LIMIT 1;"));
            triggerQuery.bindValue(QStringLiteral(":name"), triggerName);
            check(triggerQuery.exec() && triggerQuery.next(),
                  QStringLiteral("required trigger available: ") + triggerName);
        }

        QSqlQuery finalIntegrity(fixture.connection());
        check(finalIntegrity.exec(QStringLiteral("PRAGMA integrity_check;")) &&
                  finalIntegrity.next() &&
                  finalIntegrity.value(0).toString() ==
                      QStringLiteral("ok"),
              QStringLiteral("SQLite integrity check is ok"));
        check(fixture.migrations().pendingMigrations(registered).empty(),
              QStringLiteral("final migration replay has no pending migrations"));

        check(categories.deleteCategory(productCategoryId).success,
              QStringLiteral("product category cleanup"));
    }

    check(!QFileInfo(completedDatabasePath).exists(),
          QStringLiteral("temporary database cleanup"));

    check(!QSqlDatabase::contains(QStringLiteral("smartstock")),
          QStringLiteral("Qt SQL named connection removed"));

    std::fprintf(
        stdout,
        "Checks passed: %d, failed: %d\n",
        passed,
        failed);
    return failed == 0 ? 0 : 1;
}
