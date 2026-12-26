#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class ApplicationSettingsValidationMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
