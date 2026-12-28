#pragma once
#include "smartstock/repositories/RepositoryResult.h"
#include <QList>

namespace smartstock {
class AuthorizationService;

struct TradeLine {
    int productId = 0;
    int quantity = 0;
    qlonglong unitPriceMinor = 0;
    int taxBasisPoints = 0;
    qlonglong discountMinor = 0;
};

// Creates and finalizes a document atomically. Stock changes are made by database triggers.
class TradeService
{
public:
    explicit TradeService(AuthorizationService& authorization);

    [[nodiscard]] RepositoryResult<int> postSale(
        const QString& reference, int customerId, int userId, const QString& date,
        const QList<TradeLine>& lines, const QString& notes) const;
    [[nodiscard]] RepositoryResult<int> receivePurchase(
        const QString& reference, int supplierId, int userId, const QString& date,
        const QList<TradeLine>& lines, const QString& notes) const;
private:
    AuthorizationService& m_authorization;
    [[nodiscard]] RepositoryResult<int> post(bool purchase, const QString& reference,
        int partyId, int userId, const QString& date, const QList<TradeLine>& lines,
        const QString& notes) const;
};
}
