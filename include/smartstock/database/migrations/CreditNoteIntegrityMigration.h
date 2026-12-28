#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class CreditNoteIntegrityMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
