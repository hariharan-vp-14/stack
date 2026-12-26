#include "smartstock/ui/LoginDialog.h"
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AccountService.h"
#include "smartstock/repositories/RepositoryResult.h"
#include "smartstock/services/AuthorizationService.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace smartstock {
LoginDialog::LoginDialog(bool setup, AuthorizationService& authorization,
    QWidget* parent)
    : QDialog(parent), m_setup(setup), m_authorization(&authorization)
{
    setWindowTitle(setup ? tr("Set up SmartStock") : tr("Sign in to SmartStock"));
    setMinimumWidth(390);
    auto* layout = new QVBoxLayout(this);
    auto* title = new QLabel(setup ? tr("Create administrator account") : tr("SmartStock sign in"), this);
    title->setStyleSheet(QStringLiteral("font-size: 22px; font-weight: 600;"));
    layout->addWidget(title);
    if (setup) {
        auto* info = new QLabel(tr("This account will administer this database. Choose a unique password of at least 12 characters."), this);
        info->setWordWrap(true);
        layout->addWidget(info);
    }
    auto* form = new QFormLayout;
    if (setup) { m_name = new QLineEdit(this); form->addRow(tr("Full name"), m_name); }
    m_email = new QLineEdit(this);
    m_email->setPlaceholderText(tr("name@example.com"));
    form->addRow(tr("Email"), m_email);
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setMaxLength(1024);
    form->addRow(tr("Password"), m_password);
    if (setup) {
        m_confirm = new QLineEdit(this);
        m_confirm->setEchoMode(QLineEdit::Password);
        m_confirm->setMaxLength(1024);
        form->addRow(tr("Confirm password"), m_confirm);
    }
    layout->addLayout(form);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(setup ? tr("Create account") : tr("Sign in"));
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { submit(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}
void LoginDialog::submit()
{
    if (m_setup && m_password->text() != m_confirm->text()) {
        QMessageBox::warning(this, tr("Account setup"), tr("Passwords do not match."));
        return;
    }
    AuthenticationService auth;
    RepositoryResult<User> result =
        m_setup
            ? AccountService(*m_authorization).createFirstAdministrator(
                  m_name->text(),
                  m_email->text(),
                  m_password->text())
            : auth.authenticate(m_email->text(), m_password->text());
    m_password->clear();
    if (m_confirm) m_confirm->clear();
    if (!result.success) {
        m_authorization->clearSession();
        QMessageBox::warning(this, tr("Sign in"), result.error);
        return;
    }
    const auto session = m_authorization->establishSession(result.value);
    if (!session.success) {
        QMessageBox::warning(this, tr("Sign in"), session.error);
        return;
    }
    m_user = result.value;
    accept();
}
}
