#pragma once
#include "smartstock/models/User.h"
#include <QDialog>

class QLineEdit;
namespace smartstock {
class AuthorizationService;
class LoginDialog : public QDialog
{
public:
    LoginDialog(bool setup, AuthorizationService& authorization,
        QWidget* parent = nullptr);
    [[nodiscard]] User signedInUser() const { return m_user; }
private:
    void submit();
    bool m_setup;
    AuthorizationService* m_authorization = nullptr;
    User m_user;
    QLineEdit *m_name = nullptr, *m_email = nullptr, *m_password = nullptr, *m_confirm = nullptr;
};
}
