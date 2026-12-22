#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class InvoicesAndCreditNotesMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
