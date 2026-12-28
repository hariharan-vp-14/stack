#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class AuditLogReplaceProtectionMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
