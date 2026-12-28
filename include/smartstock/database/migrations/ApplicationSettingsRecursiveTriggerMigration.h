#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class ApplicationSettingsRecursiveTriggerMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
