cmake_minimum_required(VERSION 3.25)

project(SmartStock
    VERSION 0.1.0
    DESCRIPTION "SmartStock Inventory and Sales Management System"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)

add_library(SmartStockCore STATIC
    src/services/AuthenticationService.cpp
    src/services/TradeService.cpp
    src/services/DocumentService.cpp
    src/services/ReturnService.cpp
    src/services/AuthorizationService.cpp
    src/services/InventoryService.cpp
    src/services/CatalogService.cpp
    src/services/PartyService.cpp
    src/services/AccountService.cpp
    src/services/ApplicationSettingsService.cpp
    src/services/AuditService.cpp
    src/repositories/AuditRepository.cpp
    src/database/DatabaseManager.cpp
    src/database/MigrationManager.cpp
    src/models/Role.cpp
    src/models/User.cpp
    src/models/Category.cpp
    src/models/Product.cpp
    src/models/Supplier.cpp
    src/models/Customer.cpp
    src/models/Purchase.cpp
    src/models/PurchaseItem.cpp
    src/models/Sale.cpp
    src/models/SaleItem.cpp
    src/models/Payment.cpp
    src/models/Refund.cpp
    src/models/SalesReturn.cpp
    src/models/SalesReturnItem.cpp
    src/models/PurchaseReturn.cpp
    src/models/PurchaseReturnItem.cpp
    src/models/Invoice.cpp
    src/models/InvoiceItem.cpp
    src/models/CreditNote.cpp
    src/models/CreditNoteItem.cpp
    src/models/InventoryMovement.cpp
    src/models/AuditLog.cpp
    src/models/ApplicationSetting.cpp
    src/repositories/RoleRepository.cpp
    src/repositories/UserRepository.cpp
    src/repositories/CategoryRepository.cpp
    src/repositories/ProductRepository.cpp
    src/repositories/SupplierRepository.cpp
    src/repositories/CustomerRepository.cpp
    src/repositories/PurchaseRepository.cpp
    src/repositories/SalesRepository.cpp
    src/repositories/PaymentRepository.cpp
    src/repositories/RefundRepository.cpp
    src/repositories/SalesReturnRepository.cpp
    src/repositories/PurchaseReturnRepository.cpp
    src/repositories/InvoiceRepository.cpp
    src/repositories/CreditNoteRepository.cpp
    src/repositories/InventoryRepository.cpp
    src/repositories/AuditLogRepository.cpp
    src/repositories/ApplicationSettingsRepository.cpp
    src/database/migrations/RolesAndUsersMigration.cpp
    src/database/migrations/CategoriesAndProductsMigration.cpp
    src/database/migrations/SuppliersAndCustomersMigration.cpp
    src/database/migrations/PurchasesAndPurchaseItemsMigration.cpp
    src/database/migrations/SalesAndSaleItemsMigration.cpp
    src/database/migrations/PaymentsAndRefundsMigration.cpp
    src/database/migrations/SalesAndPurchaseReturnsMigration.cpp
    src/database/migrations/InvoicesAndCreditNotesMigration.cpp
    src/database/migrations/InventoryMovementsMigration.cpp
    src/database/migrations/AuditLogsAndApplicationSettingsMigration.cpp
    src/database/migrations/InventoryIntegrityMigration.cpp
    src/database/migrations/ApplicationSettingsValidationMigration.cpp
    src/database/migrations/CreditQuantityIntegrityMigration.cpp
    src/database/migrations/CreditQuantityBoundaryMigration.cpp
    src/database/migrations/CreditNoteLifecycleMigration.cpp
    src/database/migrations/CreditNoteIntegrityMigration.cpp
    src/database/migrations/AuditLogReplaceProtectionMigration.cpp
    src/database/migrations/ApplicationSettingsRecursiveTriggerMigration.cpp
)

target_include_directories(SmartStockCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(SmartStockCore PUBLIC
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network
)

add_executable(SmartStock src/main.cpp src/ui/LoginDialog.cpp src/ui/MainWindow.cpp src/ui/TradeDialog.cpp src/ui/ReturnDialog.cpp src/ui/CreditDialog.cpp)
target_link_libraries(SmartStock PRIVATE SmartStockCore)

include(CTest)
if(BUILD_TESTING)
    add_executable(SmartStockCoreTests tests/CoreTests.cpp)
    target_link_libraries(SmartStockCoreTests PRIVATE SmartStockCore)
    add_test(NAME SmartStockCoreTests COMMAND SmartStockCoreTests)

    add_executable(RepositoryIntegrationTests tests/RepositoryIntegrationTests.cpp)
    target_link_libraries(RepositoryIntegrationTests PRIVATE SmartStockCore)
    add_test(NAME RepositoryIntegrationTests COMMAND RepositoryIntegrationTests)
endif()

target_compile_definitions(SmartStock PRIVATE
    SMARTSTOCK_VERSION="${PROJECT_VERSION}"
)

if(WIN32)
    set_target_properties(SmartStock PROPERTIES
        WIN32_EXECUTABLE ON
    )
endif()
