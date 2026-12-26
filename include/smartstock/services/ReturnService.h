#pragma once
#include "smartstock/repositories/RepositoryResult.h"
#include <QList>
namespace smartstock {
struct ReturnLine { int sourceItemId=0; int quantity=0; };
class ReturnService {
public:
    [[nodiscard]] RepositoryResult<int> complete(bool purchase, int sourceId, int userId,
        const QString& reference, const QString& date, const QString& reason,
        const QList<ReturnLine>& lines) const;
};
}
