#include <QApplication>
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
        smartstock::InventoryIntegrityMigration::migration()
    };
    if (!migrationManager.applyMigrations(migrations)) {
        QMessageBox::critical(
            nullptr,
            QStringLiteral("SmartStock Migration Error"),
            migrationManager.lastError());
        return 1;
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("SmartStock - Inventory & Sales Management"));
    window.resize(960, 600);

    QLabel *status = new QLabel(
        QStringLiteral("SmartStock Phase 1\nQt Desktop Environment Ready"),
        &window);
    status->setAlignment(Qt::AlignCenter);
    status->setStyleSheet(
        QStringLiteral("font-size: 28px; color: #1f2937; background: #f8fafc;"));

    window.setCentralWidget(status);
    window.show();

    return application.exec();
}
