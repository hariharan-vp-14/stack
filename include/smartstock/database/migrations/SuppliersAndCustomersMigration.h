#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class SuppliersAndCustomersMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
