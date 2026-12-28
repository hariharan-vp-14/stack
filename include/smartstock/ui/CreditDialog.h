#pragma once
class QWidget;
namespace smartstock {
class AuthorizationService;
bool showCreditDialog(int invoiceId,int userId,AuthorizationService& authorization,QWidget* parent);
}
