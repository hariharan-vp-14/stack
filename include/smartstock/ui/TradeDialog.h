#pragma once
#include <QDialog>
#include "smartstock/services/TradeService.h"
namespace smartstock {
class AuthorizationService;

class TradeDialog : public QDialog
{
public:
    TradeDialog(bool purchase, int userId, AuthorizationService& authorization,
        QWidget* parent = nullptr);
private:
    QList<TradeLine> m_lines;
    AuthorizationService& m_authorization;
};
}
