#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class InventoryMovementsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
