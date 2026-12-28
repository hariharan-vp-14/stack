#include <QApplication>
#include <QEventLoop>
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/ui/LoginDialog.h"
#include "smartstock/ui/MainWindow.h"
#include "smartstock/repositories/RoleRepository.h"
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>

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

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("SmartStock"));
    QApplication::setApplicationVersion(QStringLiteral(SMARTSTOCK_VERSION));
    QApplication::setOrganizationName(QStringLiteral("SmartStock"));

    QCommandLineParser commandLineParser;
    commandLineParser.setApplicationDescription(
        QStringLiteral("SmartStock Inventory and Sales Management"));
    commandLineParser.addHelpOption();
    commandLineParser.addOption(
        QCommandLineOption(
            QStringList{QStringLiteral("d"), QStringLiteral("database-path")},
            QStringLiteral("Use an explicit SQLite database file path."),
            QStringLiteral("path")));
    commandLineParser.process(application);

    QString databaseFilePath;
    if (commandLineParser.isSet(QStringLiteral("database-path"))) {
        databaseFilePath =
            QDir::cleanPath(
                commandLineParser.value(QStringLiteral("database-path")));
        if (QDir(QFileInfo(databaseFilePath).absolutePath()).exists() == false &&
            !QDir().mkpath(QFileInfo(databaseFilePath).absolutePath())) {
            QMessageBox::critical(
                nullptr,
                QStringLiteral("SmartStock Database Error"),
                QStringLiteral("Unable to create the temporary database directory."));
            return 1;
        }
    } else {
        const QByteArray configuredPath =
            qgetenv("SMARTSTOCK_DATABASE_PATH");
        if (!configuredPath.isEmpty()) {
            databaseFilePath =
                QDir::cleanPath(QString::fromLocal8Bit(configuredPath));
        }
    }
    if (!databaseFilePath.isEmpty()) {
        const QString databaseDirectory =
            QFileInfo(databaseFilePath).absolutePath();
        if (!QDir(databaseDirectory).exists() &&
            !QDir().mkpath(databaseDirectory)) {
            QMessageBox::critical(
                nullptr,
                QStringLiteral("SmartStock Database Error"),
                QStringLiteral("Unable to create the configured database directory."));
            return 1;
        }
    }

    smartstock::DatabaseManager databaseManager =
        databaseFilePath.isEmpty()
            ? smartstock::DatabaseManager()
            : smartstock::DatabaseManager(
                QStringLiteral("smartstock"),
                databaseFilePath);
    if (!databaseManager.open()) {
        QMessageBox::critical(
            nullptr,
            QStringLiteral("SmartStock Database Error"),
            databaseManager.lastError());
        return 1;
    }

    smartstock::MigrationManager migrationManager;
    if (!migrationManager.initialize()) {
        QMessageBox::critical(
            nullptr,
            QStringLiteral("SmartStock Migration Error"),
            migrationManager.lastError());
        return 1;
    }

    const std::vector<smartstock::Migration> migrations = {
        smartstock::RolesAndUsersMigration::migration(),
        smartstock::CategoriesAndProductsMigration::migration(),
        smartstock::SuppliersAndCustomersMigration::migration(),
        smartstock::PurchasesAndPurchaseItemsMigration::migration(),
        smartstock::SalesAndSaleItemsMigration::migration(),
        smartstock::PaymentsAndRefundsMigration::migration(),
        smartstock::SalesAndPurchaseReturnsMigration::migration(),
        smartstock::InvoicesAndCreditNotesMigration::migration(),
        smartstock::InventoryMovementsMigration::migration(),
        smartstock::AuditLogsAndApplicationSettingsMigration::migration(),
        smartstock::InventoryIntegrityMigration::migration(),
        smartstock::ApplicationSettingsValidationMigration::migration(),
        smartstock::CreditQuantityIntegrityMigration::migration(),
        smartstock::CreditQuantityBoundaryMigration::migration(),
        smartstock::CreditNoteLifecycleMigration::migration(),
        smartstock::CreditNoteIntegrityMigration::migration(),
        smartstock::AuditLogReplaceProtectionMigration::migration(),
        smartstock::ApplicationSettingsRecursiveTriggerMigration::migration()
    };
    if (!migrationManager.applyMigrations(migrations)) {
        QMessageBox::critical(
            nullptr,
            QStringLiteral("SmartStock Migration Error"),
            migrationManager.lastError());
        return 1;
    }

    application.setQuitOnLastWindowClosed(false);
    smartstock::AuthenticationService auth;
    smartstock::AuthorizationService authorization;
    for (;;) {
        const auto setup = auth.needsAdministrator();
        if (!setup.success) {
            QMessageBox::critical(nullptr, QStringLiteral("SmartStock"), setup.error);
            return 1;
        }
        smartstock::LoginDialog login(setup.value, authorization);
        if (login.exec() != QDialog::Accepted) return 0;
        const auto user = login.signedInUser();
        const auto established = authorization.establishSession(user);
        if (!established.success) {
            QMessageBox::critical(nullptr, QStringLiteral("SmartStock"), established.error);
            return 1;
        }
        smartstock::MainWindow window(established.value, authorization);
        QEventLoop session;
        QObject::connect(&application, &QApplication::lastWindowClosed, &session, &QEventLoop::quit);
        window.show();
        session.exec();
        authorization.clearSession();
        if (!window.signedOut()) return 0;
    }
}