#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class CreditNoteLifecycleMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
