#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class CreditQuantityBoundaryMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
