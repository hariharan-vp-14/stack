#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class SalesAndSaleItemsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
