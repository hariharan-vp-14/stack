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
#include "smartstock/repositories/ApplicationSettingsRepository.h"
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/services/TradeService.h"
#include "smartstock/services/DocumentService.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include "smartstock/services/ReturnService.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/InventoryRepository.h"
#include "smartstock/repositories/PaymentRepository.h"
#include "smartstock/repositories/RefundRepository.h"
#include "smartstock/repositories/CategoryRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/repositories/SupplierRepository.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QDebug>
#include <cstdio>

using namespace smartstock;
namespace {
int passed=0, failed=0;
void check(bool condition, const QString& label)
{
    if (condition) ++passed;
    else { ++failed; std::fprintf(stderr,"FAIL %s\n",qPrintable(label)); }
}
int scalar(const QString& sql)
{
    QSqlQuery q(QSqlDatabase::database(QStringLiteral("smartstock")));
    return q.exec(sql) && q.next() ? q.value(0).toInt() : -1;
}
}
int main(int argc, char** argv)
{
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    DatabaseManager db(QStringLiteral("smartstock"),dir.filePath(QStringLiteral("test.db")));
    if (!db.open()) { qCritical() << db.lastError(); return 1; }
    MigrationManager migrations;
    const std::vector<Migration> list={
        RolesAndUsersMigration::migration(),CategoriesAndProductsMigration::migration(),
        SuppliersAndCustomersMigration::migration(),PurchasesAndPurchaseItemsMigration::migration(),
        SalesAndSaleItemsMigration::migration(),PaymentsAndRefundsMigration::migration(),
        SalesAndPurchaseReturnsMigration::migration(),InvoicesAndCreditNotesMigration::migration(),
        InventoryMovementsMigration::migration(),AuditLogsAndApplicationSettingsMigration::migration(),
        InventoryIntegrityMigration::migration(),
        ApplicationSettingsValidationMigration::migration(),
        CreditQuantityIntegrityMigration::migration(),
        CreditQuantityBoundaryMigration::migration(),
        CreditNoteLifecycleMigration::migration(),
        CreditNoteIntegrityMigration::migration(),
        AuditLogReplaceProtectionMigration::migration(),
        ApplicationSettingsRecursiveTriggerMigration::migration()};
    if (!migrations.initialize() || !migrations.applyMigrations(list)) {
        qCritical() << migrations.lastError(); return 1;
    }
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM schema_migrations"))==18,QStringLiteral("migrations"));
    AuthenticationService auth;
    check(auth.needsAdministrator().value,QStringLiteral("initial setup available"));
    check(!auth.createFirstAdministrator(QStringLiteral("Admin"),QStringLiteral("admin@example.com"),QStringLiteral("short")).success,QStringLiteral("weak password rejected"));
    const auto admin=auth.createFirstAdministrator(QStringLiteral("Admin"),QStringLiteral("admin@example.com"),QStringLiteral("A long test password 123"));
    check(admin.success,admin.error);
    if (!admin.success) return 1;
    check(!auth.needsAdministrator().value,QStringLiteral("setup closed"));
    check(!auth.createFirstAdministrator(QStringLiteral("Other"),QStringLiteral("other@example.com"),QStringLiteral("Another long password")).success,QStringLiteral("second bootstrap rejected"));
    check(auth.authenticate(QStringLiteral("ADMIN@example.com"),QStringLiteral("A long test password 123")).success,QStringLiteral("valid login"));
    check(!auth.authenticate(QStringLiteral("admin@example.com"),QStringLiteral("wrong")).success,QStringLiteral("bad password rejected"));
    ApplicationSettingsRepository settings;
    check(settings.createSetting(QStringLiteral("test.integer.zero"),QStringLiteral("0"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer zero"));
    check(settings.createSetting(QStringLiteral("test.integer.positive"),QStringLiteral("12345"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer positive"));
    check(settings.createSetting(QStringLiteral("test.integer.negative"),QStringLiteral("-12345"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer negative"));
    check(settings.createSetting(QStringLiteral("test.integer.max"),QStringLiteral("9223372036854775807"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer max boundary"));
    check(settings.createSetting(QStringLiteral("test.integer.min"),QStringLiteral("-9223372036854775808"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer min boundary"));
    check(settings.createSetting(QStringLiteral("test.integer.leading-positive"),QStringLiteral("00000000000000000001"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer leading zero positive"));
    check(settings.createSetting(QStringLiteral("test.integer.leading-zero"),QStringLiteral("00000000000000000000"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer leading zero zero"));
    check(settings.createSetting(QStringLiteral("test.integer.leading-plus"),QStringLiteral("+00000000000000000001"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer leading zero plus"));
    check(settings.createSetting(QStringLiteral("test.integer.leading-negative"),QStringLiteral("-00000000000000000001"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer leading zero negative"));
    check(!settings.createSetting(QStringLiteral("test.integer.whitespace"),QStringLiteral(" 1 "),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer surrounded whitespace rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.unicode"),QString::fromUtf8("\xD9\xA1"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer unicode digit rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.plus"),QStringLiteral("+"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer standalone plus rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.minus"),QStringLiteral("-"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer standalone minus rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.empty"),QStringLiteral(""),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer empty repository rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.alpha"),QStringLiteral("abc"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer alphabetic rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.mixed"),QStringLiteral("12abc"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer mixed rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.decimal"),QStringLiteral("12.5"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer decimal rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.overflow"),QStringLiteral("9223372036854775808"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer positive overflow rejected"));
    check(!settings.createSetting(QStringLiteral("test.integer.underflow"),QStringLiteral("-9223372036854775809"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer negative overflow rejected"));
    QSqlQuery settingsSql(QSqlDatabase::database(QStringLiteral("smartstock")));
    check(settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.valid','42','INTEGER')")),QStringLiteral("integer direct valid insert"));
    check(settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.leading-positive','00000000000000000001','INTEGER')")),QStringLiteral("integer direct leading zero positive insert"));
    check(settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.leading-zero','00000000000000000000','INTEGER')")),QStringLiteral("integer direct leading zero zero insert"));
    check(settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.leading-plus','+00000000000000000001','INTEGER')")),QStringLiteral("integer direct leading zero plus insert"));
    check(settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.leading-negative','-00000000000000000001','INTEGER')")),QStringLiteral("integer direct leading zero negative insert"));
    check(!settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.invalid','+','INTEGER')")),QStringLiteral("integer direct plus insert rejected"));
    check(!settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.empty',' ','INTEGER')")),QStringLiteral("integer direct empty insert rejected"));
    check(!settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.padded',' 1 ','INTEGER')")),QStringLiteral("integer direct padded insert rejected"));
    check(!settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.alpha','123x','INTEGER')")),QStringLiteral("integer direct alphabetic insert rejected"));
    check(!settingsSql.exec(QStringLiteral("INSERT INTO application_settings(key,value,value_type) VALUES('test.direct.overflow','9223372036854775808','INTEGER')")),QStringLiteral("integer direct overflow insert rejected"));
    check(settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='43' WHERE key='test.direct.valid'")),QStringLiteral("integer direct valid update"));
    check(settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='00000000000000000044' WHERE key='test.direct.valid'")),QStringLiteral("integer direct leading zero valid update"));
    check(!settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='-' WHERE key='test.direct.valid'")),QStringLiteral("integer direct minus update rejected"));
    check(!settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='' WHERE key='test.direct.valid'")),QStringLiteral("integer direct empty update rejected"));
    check(!settingsSql.exec(QStringLiteral("UPDATE application_settings SET value=' 44 ' WHERE key='test.direct.valid'")),QStringLiteral("integer direct padded update rejected"));
    check(!settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='12.5' WHERE key='test.direct.valid'")),QStringLiteral("integer direct decimal update rejected"));
    check(!settingsSql.exec(QStringLiteral("UPDATE application_settings SET value='-9223372036854775809' WHERE key='test.direct.valid'")),QStringLiteral("integer direct underflow update rejected"));
    check(scalar(QStringLiteral("SELECT value FROM application_settings WHERE key='test.direct.valid'"))==44,QStringLiteral("failed integer updates preserve existing setting"));
    check(settings.upsertSetting(QStringLiteral("test.integer.upsert"),QStringLiteral("99"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer upsert create"));
    check(settings.upsertSetting(QStringLiteral("test.integer.upsert"),QStringLiteral("100"),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer upsert update"));
    check(!settings.upsertSetting(QStringLiteral("test.integer.upsert"),QStringLiteral(""),QStringLiteral("INTEGER"),QString(),admin.value.id()).success,QStringLiteral("integer upsert invalid rejected"));
    check(scalar(QStringLiteral("SELECT value FROM application_settings WHERE key='test.integer.upsert'"))==100,QStringLiteral("failed integer upsert preserves setting"));
    const auto category=CategoryRepository().createCategory(QStringLiteral("Test category"),QString());
    check(category.success,category.error);
    if (!category.success) return 1;
    const auto product=ProductRepository().createProduct(QStringLiteral("TEST-1"),QString(),QStringLiteral("Test product"),QString(),category.value,100,250,5,1);
    check(product.success,product.error);
    if (!product.success) return 1;
    const auto supplier=SupplierRepository().createSupplier(QStringLiteral("Test supplier"),{},{},{},{},{},{});
    check(supplier.success,supplier.error);
    if (!supplier.success) return 1;
    AuthorizationService documentAuthorization;
    check(documentAuthorization.establishSession(admin.value).success,
          QStringLiteral("document administrator session"));
    TradeService trades(documentAuthorization);
    const auto sale=trades.postSale(QStringLiteral("S-1"),0,admin.value.id(),QStringLiteral("2026-01-01"),{{product.value,2,250,1000,0}},{});
    check(sale.success,sale.error);
    check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==3,QStringLiteral("sale stock"));
    check(scalar(QStringLiteral("SELECT total_minor FROM sales WHERE reference_number='S-1'"))==550,QStringLiteral("sale total"));
    DocumentService documents(documentAuthorization);
    const auto invoice=documents.issueInvoice(sale.value,QStringLiteral("INV-1"),QStringLiteral("2026-01-01"),{},{},admin.value.id());
    check(invoice.success,invoice.error);
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM invoice_items"))==1,QStringLiteral("invoice items copied"));
    check(!documents.issueInvoice(sale.value,QStringLiteral("INV-2"),QStringLiteral("2026-01-01"),{},{},admin.value.id()).success,QStringLiteral("duplicate invoice rejected"));
    if (!invoice.success) return 1;
    const auto credit=documents.creditEntireInvoice(invoice.value,QStringLiteral("CN-1"),QStringLiteral("2026-01-01"),QStringLiteral("Test return"),admin.value.id());
    check(credit.success,credit.error);
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM credit_note_items"))==1,QStringLiteral("credit items copied"));
    check(!documents.creditEntireInvoice(invoice.value,QStringLiteral("CN-2"),QStringLiteral("2026-01-01"),QStringLiteral("Duplicate"),admin.value.id()).success,QStringLiteral("excess credit rejected"));
    if (credit.success) check(documents.voidCreditNote(credit.value,admin.value.id()).success,QStringLiteral("credit voided"));
    const auto invoiceItems=InvoiceRepository().findItemsByInvoiceId(invoice.value);
    if (invoiceItems.success && !invoiceItems.value.empty()) {
        auto partial=documents.creditItems(invoice.value,QStringLiteral("CN-PART"),QStringLiteral("2026-01-01"),
            QStringLiteral("Partial return"),admin.value.id(),{{invoiceItems.value.front().id(),1}});
        check(partial.success,partial.error);
        check(scalar(QStringLiteral("SELECT amount_minor FROM credit_notes WHERE credit_note_number='CN-PART'"))==275,QStringLiteral("partial credit total"));
        if (partial.success) check(documents.voidCreditNote(partial.value,admin.value.id()).success,QStringLiteral("partial credit void"));
    } else check(false,QStringLiteral("invoice items available"));
    const auto payment=documents.recordPayment(sale.value,0,QStringLiteral("PAY-1"),550,QStringLiteral("CASH"),QStringLiteral("2026-01-01"),{},admin.value.id());
    check(payment.success,payment.error);
    if (payment.success) {
        const auto refund=documents.recordRefund(payment.value,QStringLiteral("REF-1"),100,QStringLiteral("CASH"),QStringLiteral("Test"),QStringLiteral("2026-01-01"),admin.value.id());
        check(refund.success,refund.error);
    }
    const int saleCount=scalar(QStringLiteral("SELECT COUNT(*) FROM sales"));
    const int movementCount=scalar(QStringLiteral("SELECT COUNT(*) FROM inventory_movements"));
    const auto rejected=trades.postSale(QStringLiteral("S-BAD"),0,admin.value.id(),QStringLiteral("2026-01-01"),{{product.value,9,250,0,0}},{});
    check(!rejected.success,QStringLiteral("oversell rejected"));
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM sales"))==saleCount,QStringLiteral("sale rollback"));
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM inventory_movements"))==movementCount,QStringLiteral("movement rollback"));
    check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==3,QStringLiteral("stock rollback"));
    const auto purchase=trades.receivePurchase(QStringLiteral("P-1"),supplier.value,admin.value.id(),QStringLiteral("2026-01-01"),{{product.value,4,100,0,0}},{});
    check(purchase.success,purchase.error);
    check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==7,QStringLiteral("purchase stock"));
    check(!trades.receivePurchase(QStringLiteral("P-1"),supplier.value,admin.value.id(),QStringLiteral("2026-01-01"),{{product.value,1,100,0,0}},{ }).success,QStringLiteral("duplicate purchase rejected"));
    const auto saleItems=SalesRepository().findItemsBySaleId(sale.value);
    if (saleItems.success && !saleItems.value.empty()) {
        const int item=saleItems.value.front().id();
        ReturnService returns(documentAuthorization);
        auto ret=returns.complete(false,sale.value,admin.value.id(),QStringLiteral("SR-1"),QStringLiteral("2026-01-02"),QStringLiteral("Test"),{{item,1}});
        check(ret.success,ret.error);
        check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==8,QStringLiteral("sales return stock"));
        check(!returns.complete(false,sale.value,admin.value.id(),QStringLiteral("SR-2"),QStringLiteral("2026-01-02"),QStringLiteral("Test"),{{item,2}}).success,QStringLiteral("cumulative return rejected"));
    } else check(false,QStringLiteral("sale items available"));
    if (purchase.success) {
        const auto purchaseItems=PurchaseRepository().findItemsByPurchaseId(purchase.value);
        if (purchaseItems.success && !purchaseItems.value.empty()) {
            ReturnService returns(documentAuthorization);
            auto ret=returns.complete(true,purchase.value,admin.value.id(),QStringLiteral("PR-1"),QStringLiteral("2026-01-02"),QStringLiteral("Test"),{{purchaseItems.value.front().id(),2}});
            check(ret.success,ret.error);
            check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==6,QStringLiteral("purchase return stock"));
        } else check(false,QStringLiteral("purchase items available"));
    }
    const auto reconciled=InventoryRepository().reconcileAllStock();
    check(reconciled.success && reconciled.value,QStringLiteral("stock reconciliation"));
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM audit_logs"))>=7,QStringLiteral("workflow audit trail"));
    QSqlQuery inject(QSqlDatabase::database(QStringLiteral("smartstock")));
    check(inject.exec(QStringLiteral("CREATE TEMP TRIGGER fail_sale_audit BEFORE INSERT ON audit_logs WHEN NEW.entity_type='SALE' BEGIN SELECT RAISE(ABORT,'test failure'); END")),QStringLiteral("failure injection"));
    const int before=scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"));
    check(!trades.postSale(QStringLiteral("S-AUDIT-FAIL"),0,admin.value.id(),QStringLiteral("2026-01-01"),{{product.value,1,250,0,0}},{}).success,QStringLiteral("audit failure rejected"));
    check(scalar(QStringLiteral("SELECT stock_quantity FROM products WHERE sku='TEST-1'"))==before,QStringLiteral("audit failure stock rollback"));
    check(scalar(QStringLiteral("SELECT COUNT(*) FROM sales WHERE reference_number='S-AUDIT-FAIL'"))==0,QStringLiteral("audit failure document rollback"));
    inject.exec(QStringLiteral("DROP TRIGGER fail_sale_audit"));
    check(auth.resetPassword(admin.value.id(),QStringLiteral("A replacement test password")).success,QStringLiteral("password reset"));
    check(!auth.authenticate(QStringLiteral("admin@example.com"),QStringLiteral("A long test password 123")).success,QStringLiteral("old password rejected"));
    check(auth.authenticate(QStringLiteral("admin@example.com"),QStringLiteral("A replacement test password")).success,QStringLiteral("new password accepted"));
    const auto overflowInvoiceItems =
        InvoiceRepository().findItemsByInvoiceId(invoice.value);
    bool overflowFixtureReady =
        overflowInvoiceItems.success && !overflowInvoiceItems.value.empty();
    if (overflowFixtureReady) {
        QSqlQuery injectOverflow(QSqlDatabase::database(
            QStringLiteral("smartstock")));
        overflowFixtureReady =
            injectOverflow.exec(QStringLiteral(
                "DROP TRIGGER trg_invoice_items_prevent_update;")) &&
            injectOverflow.exec(QStringLiteral(
                "DROP TRIGGER trg_invoice_items_quantity_supported_update;")) &&
            injectOverflow.exec(QStringLiteral(
                "UPDATE invoice_items SET unit_selling_price_minor="
                "9223372036854775807 WHERE id=%1;")
                    .arg(overflowInvoiceItems.value.front().id()));
    }
    check(overflowFixtureReady,
          QStringLiteral("seed disposable full-credit overflow fixture"));
    if (overflowFixtureReady) {
        const int creditCountBeforeOverflow =
            scalar(QStringLiteral("SELECT COUNT(*) FROM credit_notes"));
        const int creditAuditCountBeforeOverflow =
            scalar(QStringLiteral(
                "SELECT COUNT(*) FROM audit_logs "
                "WHERE entity_type='CREDIT_NOTE'"));
        check(!documents.creditEntireInvoice(
                   invoice.value,
                   QStringLiteral("CN-OVERFLOW"),
                   QStringLiteral("2026-01-02"),
                   QStringLiteral("Overflow regression"),
                   admin.value.id()).success,
              QStringLiteral("full-credit multiplication overflow rejected"));
        check(scalar(QStringLiteral(
                  "SELECT COUNT(*) FROM credit_notes")) ==
                  creditCountBeforeOverflow &&
                  scalar(QStringLiteral(
                      "SELECT COUNT(*) FROM audit_logs "
                      "WHERE entity_type='CREDIT_NOTE'")) ==
                      creditAuditCountBeforeOverflow,
              QStringLiteral(
                  "full-credit overflow leaves no note or audit mutation"));
    }
    QSqlQuery fk(QSqlDatabase::database(QStringLiteral("smartstock")));
    check(fk.exec(QStringLiteral("PRAGMA foreign_key_check")) && !fk.next(),QStringLiteral("foreign keys"));
    fk.finish();
    std::printf("Checks passed: %d, failed: %d\n",passed,failed);
    std::fflush(stdout);
    return failed ? 1 : 0;
}
