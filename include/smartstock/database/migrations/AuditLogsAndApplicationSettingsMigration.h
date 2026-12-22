#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class AuditLogsAndApplicationSettingsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
