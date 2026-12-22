#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class SalesAndPurchaseReturnsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
