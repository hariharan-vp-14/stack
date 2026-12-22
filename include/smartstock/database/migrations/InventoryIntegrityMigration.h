#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class InventoryIntegrityMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
