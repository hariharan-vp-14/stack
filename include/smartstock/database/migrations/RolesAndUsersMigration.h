#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class RolesAndUsersMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
