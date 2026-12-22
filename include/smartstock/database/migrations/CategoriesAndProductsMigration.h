#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class CategoriesAndProductsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
