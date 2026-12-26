#pragma once
#include "smartstock/models/User.h"
#include <QMainWindow>
#include <QHash>
class QTabWidget;
class QListWidget;
class QTableWidget;
class QPushButton;
class QLabel;

namespace smartstock {
class AuthorizationService;
class MainWindow : public QMainWindow
{
public:
    MainWindow(User user, AuthorizationService& authorization,
        QWidget* parent = nullptr);
    [[nodiscard]] bool signedOut() const { return m_signedOut; }
private:
    void addPage(const QString& name, const QStringList& columns, bool editable = false);
    void refresh();
    void editCurrent(bool create);
    void refreshPage(const QString& name);
    void editProduct(int id);
    void editCategory(int id);
    void editContact(int id, bool supplier);
    void createAccount();
    void editAccount(int id);
    void resetAccountPassword();
    void documentAction(const QString& action);
    void adjustStock();
    [[nodiscard]] int selectedId(const QString& page) const;
    User m_user;
    bool m_admin = false;
    bool m_signedOut = false;
    AuthorizationService* m_authorization = nullptr;
    QTabWidget* m_tabs = nullptr;
    QListWidget* m_navigation = nullptr;
    QHash<QString, QTableWidget*> m_tables;
    QLabel* m_summary = nullptr;
};
}
