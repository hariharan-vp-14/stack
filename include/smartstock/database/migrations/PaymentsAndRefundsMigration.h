#pragma once

#include "smartstock/database/MigrationManager.h"

namespace smartstock {

class PaymentsAndRefundsMigration
{
public:
    [[nodiscard]] static Migration migration();
};

} // namespace smartstock
