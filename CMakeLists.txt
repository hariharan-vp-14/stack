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

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

add_executable(SmartStock
    src/main.cpp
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
)

target_include_directories(SmartStock PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(SmartStock PRIVATE
    Qt6::Widgets
    Qt6::Sql
)

target_compile_definitions(SmartStock PRIVATE
    SMARTSTOCK_VERSION="${PROJECT_VERSION}"
)

if(WIN32)
    set_target_properties(SmartStock PROPERTIES
        WIN32_EXECUTABLE ON
    )
endif()
