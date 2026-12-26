#pragma once
#include <QDialog>
#include "smartstock/services/TradeService.h"
namespace smartstock {
class TradeDialog : public QDialog
{
public:
    TradeDialog(bool purchase, int userId, QWidget* parent = nullptr);
private:
    QList<TradeLine> m_lines;
};
}
