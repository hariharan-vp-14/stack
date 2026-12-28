#pragma once
class QWidget;
namespace smartstock {
class AuthorizationService;
bool showReturnDialog(bool purchase, int sourceId, int userId,
    AuthorizationService& authorization, QWidget* parent);
}
