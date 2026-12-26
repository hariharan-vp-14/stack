#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class CreditQuantityIntegrityMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
