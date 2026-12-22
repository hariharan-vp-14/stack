#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class PurchasesAndPurchaseItemsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
