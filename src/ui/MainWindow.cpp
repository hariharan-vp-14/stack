#include "smartstock/ui/MainWindow.h"
#include "smartstock/ui/TradeDialog.h"
#include "smartstock/ui/ReturnDialog.h"
#include "smartstock/ui/CreditDialog.h"
#include "smartstock/repositories/InventoryRepository.h"
#include "smartstock/repositories/AuditRepository.h"
#include "smartstock/services/DocumentService.h"
#include <QDate>
#include <QUuid>
#include "smartstock/services/AuthenticationService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/services/InventoryService.h"
#include "smartstock/services/CatalogService.h"
#include "smartstock/services/PartyService.h"
#include "smartstock/services/AccountService.h"
#include "smartstock/services/AuditService.h"
#include "smartstock/repositories/CategoryRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/repositories/CustomerRepository.h"
#include "smartstock/repositories/SupplierRepository.h"
#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include "smartstock/repositories/CreditNoteRepository.h"
#include "smartstock/repositories/SalesReturnRepository.h"
#include "smartstock/repositories/PurchaseReturnRepository.h"
#include "smartstock/repositories/PaymentRepository.h"
#include "smartstock/repositories/RefundRepository.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QTabBar>
#include <QFileDialog>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <limits>

namespace smartstock {
namespace {
QString money(qlonglong minor)
{
    return QStringLiteral("%1.%2").arg(minor / 100).arg(minor % 100, 2, 10, QLatin1Char('0'));
}
bool parseMoney(const QString& text, qlonglong& value)
{
    static const QRegularExpression pattern(QStringLiteral("^([0-9]{1,15})(?:\\.([0-9]{1,2}))?$"));
    auto match = pattern.match(text.trimmed());
    if (!match.hasMatch()) return false;
    bool ok = false;
    const qlonglong whole = match.captured(1).toLongLong(&ok);
    if (!ok || whole > (std::numeric_limits<qlonglong>::max() - 99) / 100) return false;
    value = whole * 100 + match.captured(2).leftJustified(2, QLatin1Char('0')).toInt();
    return true;
}
class Editor : public QDialog
{
public:
    explicit Editor(const QString& title, QWidget* parent) : QDialog(parent) {
        setWindowTitle(title);
        setMinimumWidth(400);
        auto* layout = new QVBoxLayout(this);
        form = new QFormLayout;
        layout->addLayout(form);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
    void field(const QString& key, const QString& value = {}, bool secret = false) {
        auto* input = new QLineEdit(value, this);
        if (secret) input->setEchoMode(QLineEdit::Password);
        fields.insert(key, input);
        form->addRow(key, input);
    }
    void choice(const QString& key, const QList<QPair<QString,int>>& options, int current) {
        auto* input = new QComboBox(this);
        for (const auto& option : options) input->addItem(option.first, option.second);
        const int index = input->findData(current);
        if (index >= 0) input->setCurrentIndex(index);
        choices.insert(key, input);
        form->addRow(key, input);
    }
    QString value(const QString& key) const { return fields.value(key)->text().trimmed(); }
    QString secret(const QString& key) const { return fields.value(key)->text(); }
    int selected(const QString& key) const { return choices.value(key)->currentData().toInt(); }
private:
    QFormLayout* form;
    QHash<QString,QLineEdit*> fields;
    QHash<QString,QComboBox*> choices;
};
void append(QTableWidget* table, const QStringList& values)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int col = 0; col < values.size(); ++col)
        table->setItem(row, col, new QTableWidgetItem(values[col]));
}
template<typename Result, typename Mapper>
void populate(QTableWidget* table, const Result& result, Mapper mapper, QWidget* parent)
{
    table->setRowCount(0);
    if (!result.success) {
        QMessageBox::warning(parent, QObject::tr("Unable to load records"), result.error);
        return;
    }
    for (const auto& item : result.value) append(table, mapper(item));
    table->resizeColumnsToContents();
}
void filterRows(QTableWidget* table, const QString& text)
{
    table->setProperty("filterText",text);
    for (int row=0; row<table->rowCount(); ++row) {
        bool match=text.isEmpty();
        for (int col=0; !match && col<table->columnCount(); ++col)
            if (auto* item=table->item(row,col)) match=item->text().contains(text,Qt::CaseInsensitive);
        table->setRowHidden(row,!match);
    }
}
void exportTable(QTableWidget* table, QWidget* parent)
{
    const QString path=QFileDialog::getSaveFileName(parent,QObject::tr("Export records"),QString(),QObject::tr("CSV files (*.csv)"));
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { QMessageBox::warning(parent,QObject::tr("Export"),file.errorString()); return; }
    QTextStream out(&file);
    auto escape=[](QString value) {
        // Prevent spreadsheet software from interpreting text as a formula.
        if (!value.isEmpty() && (QStringLiteral("=+-@").contains(value[0]) || value[0].unicode()==9 || value[0].unicode()==13)) value.prepend(QLatin1Char('\''));
        value.replace(QStringLiteral("\""),QStringLiteral("\"\""));
        return QStringLiteral("\"")+value+QStringLiteral("\"");
    };
    QStringList cells;
    for (int col=0; col<table->columnCount(); ++col)
        cells.append(escape(table->horizontalHeaderItem(col)?table->horizontalHeaderItem(col)->text():QString()));
    out << cells.join(QLatin1Char(',')) << "\r\n";
    for (int row=0; row<table->rowCount(); ++row) {
        if (table->isRowHidden(row)) continue;
        cells.clear();
        for (int col=0; col<table->columnCount(); ++col)
            cells.append(escape(table->item(row,col)?table->item(row,col)->text():QString()));
        out << cells.join(QLatin1Char(',')) << "\r\n";
    }
    out.flush();
    if (out.status()!=QTextStream::Ok || !file.commit()) QMessageBox::warning(parent,QObject::tr("Export"),file.errorString());
}
QString number(int value) { return QString::number(value); }
bool report(QWidget* parent, const QString& error) {
    QMessageBox::warning(parent, QObject::tr("SmartStock"), error);
    return false;
}
QList<QPair<QString,int>> activeOptions() {
    return {{QObject::tr("Active"),1},{QObject::tr("Inactive"),0}};
}
}

MainWindow::MainWindow(User user, AuthorizationService& authorization,
    QWidget* parent)
    : QMainWindow(parent),
      m_user(std::move(user)),
      m_authorization(&authorization)
{
    const auto administrator =
        m_authorization->isAdministrator();
    m_admin = administrator.success && administrator.value;
    setWindowTitle(tr("SmartStock - Inventory & Sales Management"));
    resize(1150, 720);
    auto* bar = addToolBar(tr("Account"));
    bar->setMovable(false);
    auto* identity = new QLabel(tr("  %1  •  %2  ").arg(m_user.fullName(), m_admin ? tr("Administrator") : tr("Employee")), this);
    bar->addWidget(identity);
    auto* signout = new QPushButton(tr("Sign out"), this);
    bar->addWidget(signout);
    connect(signout, &QPushButton::clicked, this, [this] {
        m_authorization->clearSession();
        m_signedOut = true;
        close();
    });
    auto* workspace = new QWidget(this);
    auto* workspaceLayout = new QHBoxLayout(workspace);
    workspaceLayout->setContentsMargins(8,8,8,8);
    m_navigation = new QListWidget(workspace);
    m_navigation->setFixedWidth(185);
    m_tabs = new QTabWidget(workspace);
    m_tabs->tabBar()->hide();
    workspaceLayout->addWidget(m_navigation);
    workspaceLayout->addWidget(m_tabs,1);
    setCentralWidget(workspace);
    m_summary = new QLabel(this);
    m_summary->setAlignment(Qt::AlignCenter);
    m_summary->setStyleSheet(QStringLiteral("font-size: 22px; padding: 32px;"));
    m_tabs->addTab(m_summary, tr("Dashboard"));
    m_navigation->addItem(tr("Dashboard"));
    addPage(tr("Products"), {tr("ID"),tr("SKU"),tr("Name"),tr("Category ID"),tr("Stock"),tr("Selling price"),tr("Status")}, m_admin);
    addPage(tr("Stock movements"), {tr("ID"),tr("Product ID"),tr("Type"),tr("Change"),tr("Before"),tr("After"),tr("Date")});
    addPage(tr("Categories"), {tr("ID"),tr("Name"),tr("Description"),tr("Status")}, m_admin);
    addPage(tr("Customers"), {tr("ID"),tr("Name"),tr("Email"),tr("Phone"),tr("Status")}, m_admin);
    addPage(tr("Suppliers"), {tr("ID"),tr("Name"),tr("Contact"),tr("Email"),tr("Status")}, m_admin);
    addPage(tr("Sales"), {tr("ID"),tr("Reference"),tr("Customer ID"),tr("Date"),tr("Status"),tr("Total")});
    addPage(tr("Purchases"), {tr("ID"),tr("Reference"),tr("Supplier ID"),tr("Date"),tr("Status"),tr("Total")});
    addPage(tr("Invoices"), {tr("ID"),tr("Number"),tr("Sale ID"),tr("Date"),tr("Status"),tr("Total")});
    addPage(tr("Credit notes"), {tr("ID"),tr("Number"),tr("Invoice ID"),tr("Date"),tr("Status"),tr("Amount")});
    addPage(tr("Sales returns"), {tr("ID"),tr("Reference"),tr("Sale ID"),tr("Date"),tr("Status"),tr("Total")});
    addPage(tr("Purchase returns"), {tr("ID"),tr("Reference"),tr("Purchase ID"),tr("Date"),tr("Status"),tr("Total")});
    addPage(tr("Payments"), {tr("ID"),tr("Reference"),tr("Sale ID"),tr("Purchase ID"),tr("Status"),tr("Amount")});
    addPage(tr("Refunds"), {tr("ID"),tr("Reference"),tr("Payment ID"),tr("Date"),tr("Status"),tr("Amount")});
    if (m_admin) addPage(tr("Audit log"), {tr("ID"),tr("User ID"),tr("Action"),tr("Entity"),tr("Record ID"),tr("Date")});
    if (m_admin) addPage(tr("Users"), {tr("ID"),tr("Name"),tr("Email"),tr("Role ID"),tr("Status")}, true);
    connect(m_navigation,&QListWidget::currentRowChanged,m_tabs,&QTabWidget::setCurrentIndex);
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) { m_navigation->setCurrentRow(index); refresh(); });
    m_navigation->setCurrentRow(0);
    refresh();
}

void MainWindow::addPage(const QString& name, const QStringList& columns, bool editable)
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    auto* actions = new QHBoxLayout;
    auto* reload = new QPushButton(tr("Refresh"), page);
    actions->addWidget(reload);
    connect(reload, &QPushButton::clicked, this, [this] { refresh(); });
    if (name == tr("Sales") || (name == tr("Purchases") && m_admin)) {
        const bool purchase = name == tr("Purchases");
        auto* post = new QPushButton(purchase ? tr("Receive purchase") : tr("Complete sale"), page);
        actions->addWidget(post);
        connect(post, &QPushButton::clicked, this, [this,purchase] {
            const auto authorization = purchase
                ? m_authorization->requireAdministrator()
                : m_authorization->requireAuthenticated();
            if (!authorization.success) { report(this, authorization.error); return; }
            TradeDialog dialog(purchase,m_user.id(),*m_authorization,this);
            if (dialog.exec() == QDialog::Accepted) refresh();
        });
    }
    auto actionButton = [this,actions,page](const QString& label, const QString& action) {
        auto* button = new QPushButton(label,page);
        actions->addWidget(button);
        connect(button,&QPushButton::clicked,this,[this,action] { documentAction(action); });
    };
    if (name == tr("Users") && m_admin) {
        auto* reset=new QPushButton(tr("Reset password"),page);
        actions->addWidget(reset);
        connect(reset,&QPushButton::clicked,this,[this] { resetAccountPassword(); });
    }
    if (name == tr("Products") && m_admin) {
        auto* adjust = new QPushButton(tr("Adjust stock"),page);
        actions->addWidget(adjust);
        connect(adjust,&QPushButton::clicked,this,[this] { adjustStock(); });
    }
    if (name == tr("Sales") || (name == tr("Purchases") && m_admin)) {
        const bool purchase = name == tr("Purchases");
        auto* ret = new QPushButton(tr("Create return"),page);
        actions->addWidget(ret);
        connect(ret,&QPushButton::clicked,this,[this,purchase] {
            const auto authorization = purchase
                ? m_authorization->requireAdministrator()
                : m_authorization->requireAuthenticated();
            if (!authorization.success) { report(this, authorization.error); return; }
            const int id=selectedId(purchase?tr("Purchases"):tr("Sales"));
            if (!id) { report(this,tr("Select a record first.")); return; }
            if (showReturnDialog(purchase,id,m_user.id(),*m_authorization,this)) refresh();
        });
    }
    if (name == tr("Sales")) {
        actionButton(tr("Issue invoice"),QStringLiteral("invoice"));
        actionButton(tr("Record payment"),QStringLiteral("sale-payment"));
    }
    if (name == tr("Purchases") && m_admin)
        actionButton(tr("Record payment"),QStringLiteral("purchase-payment"));
    if (name == tr("Invoices") && m_admin) {
        auto* partial=new QPushButton(tr("Credit selected items"),page);
        actions->addWidget(partial);
        connect(partial,&QPushButton::clicked,this,[this] {
            const auto authorization = m_authorization->requireAdministrator();
            if (!authorization.success) { report(this, authorization.error); return; }
            const int id=selectedId(tr("Invoices"));
            if (!id) { report(this,tr("Select an invoice first.")); return; }
            if (showCreditDialog(id,m_user.id(),*m_authorization,this)) refresh();
        });
    }
    if (name == tr("Invoices") && m_admin)
        actionButton(tr("Credit entire invoice"),QStringLiteral("credit"));
    if (name == tr("Credit notes") && m_admin)
        actionButton(tr("Void selected"),QStringLiteral("void-credit"));
    if (name == tr("Payments") && m_admin)
        actionButton(tr("Record refund"),QStringLiteral("refund"));
    if (editable) {
        auto* add = new QPushButton(tr("Add"), page);
        actions->addWidget(add);
        connect(add, &QPushButton::clicked, this, [this] { editCurrent(true); });
        {
            auto* edit = new QPushButton(tr("Edit selected"), page);
            actions->addWidget(edit);
            connect(edit, &QPushButton::clicked, this, [this] { editCurrent(false); });
        }
    }
    actions->addStretch();
    layout->addLayout(actions);
    auto* table = new QTableWidget(0, columns.size(), page);
    table->setHorizontalHeaderLabels(columns);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table);
    auto* search = new QLineEdit(page);
    search->setPlaceholderText(tr("Search records"));
    search->setMaximumWidth(240);
    actions->insertWidget(0,search);
    connect(search,&QLineEdit::textChanged,table,[table](const QString& value) { filterRows(table,value); });
    auto* exportButton = new QPushButton(tr("Export CSV"),page);
    actions->addWidget(exportButton);
    connect(exportButton,&QPushButton::clicked,this,[this,table] { exportTable(table,this); });
    m_tables.insert(name, table);
    m_tabs->addTab(page, name);
    m_navigation->addItem(name);
    if (editable)
        connect(table, &QTableWidget::cellDoubleClicked, this, [this] { editCurrent(false); });
}

int MainWindow::selectedId(const QString& page) const
{
    auto* table = m_tables.value(page);
    if (!table || table->currentRow() < 0 || !table->item(table->currentRow(), 0)) return 0;
    return table->item(table->currentRow(), 0)->text().toInt();
}

void MainWindow::refresh()
{
    const QString name = m_tabs->tabText(m_tabs->currentIndex());
    if (name == tr("Dashboard")) {
        const auto products = ProductRepository().findAll();
        if (!products.success) { m_summary->setText(products.error); return; }
        int low = 0;
        for (const auto& p : products.value)
            if (p.isActive() && p.stockQuantity() <= p.lowStockThreshold()) ++low;
        m_summary->setText(tr("SmartStock\n\n%1 products  •  %2 at or below reorder level\n\nSelect a section to view records.").arg(products.value.size()).arg(low));
    } else refreshPage(name);
}

void MainWindow::refreshPage(const QString& name)
{
    auto* table = m_tables.value(name);
    if (!table) return;
    if (name == tr("Products"))
        populate(table, ProductRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.sku(),p.name(),number(p.categoryId()),number(p.stockQuantity()),money(p.sellingPriceMinor()),p.isActive()?tr("Active"):tr("Inactive")};
        }, this);
    else if (name == tr("Stock movements"))
        populate(table, InventoryRepository().findAllMovements(), [](const auto& p) {
            return QStringList{number(p.id()),number(p.productId()),p.movementType(),number(p.quantityChange()),number(p.quantityBefore()),number(p.quantityAfter()),p.movementDate()};
        }, this);
    else if (name == tr("Categories"))
        populate(table, CategoryRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.name(),p.description(),p.isActive()?tr("Active"):tr("Inactive")};
        }, this);
    else if (name == tr("Customers"))
        populate(table, CustomerRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.name(),p.email(),p.phone(),p.isActive()?tr("Active"):tr("Inactive")};
        }, this);
    else if (name == tr("Suppliers"))
        populate(table, SupplierRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.name(),p.contactPerson(),p.email(),p.isActive()?tr("Active"):tr("Inactive")};
        }, this);
    else if (name == tr("Sales"))
        populate(table, SalesRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),number(p.customerId()),p.saleDate(),p.status(),money(p.totalMinor())};
        }, this);
    else if (name == tr("Purchases"))
        populate(table, PurchaseRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),number(p.supplierId()),p.purchaseDate(),p.status(),money(p.totalMinor())};
        }, this);
    else if (name == tr("Invoices"))
        populate(table, InvoiceRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.invoiceNumber(),number(p.saleId()),p.issueDate(),p.status(),money(p.totalMinor())};
        }, this);
    else if (name == tr("Credit notes"))
        populate(table, CreditNoteRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.creditNoteNumber(),number(p.invoiceId()),p.issueDate(),p.status(),money(p.amountMinor())};
        }, this);
    else if (name == tr("Sales returns"))
        populate(table, SalesReturnRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),number(p.saleId()),p.returnDate(),p.status(),money(p.totalMinor())};
        }, this);
    else if (name == tr("Purchase returns"))
        populate(table, PurchaseReturnRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),number(p.purchaseId()),p.returnDate(),p.status(),money(p.totalMinor())};
        }, this);
    else if (name == tr("Payments"))
        populate(table, PaymentRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),p.saleId()?number(p.saleId()):QString(),p.purchaseId()?number(p.purchaseId()):QString(),p.status(),money(p.amountMinor())};
        }, this);
    else if (name == tr("Refunds"))
        populate(table, RefundRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.referenceNumber(),number(p.originalPaymentId()),p.refundDate(),p.status(),money(p.amountMinor())};
        }, this);
    else if (name == tr("Audit log")) {
        table->setRowCount(0);
        AuditService audits(*m_authorization);
        const auto entries=audits.findAll();
        if (!entries.success) report(this,entries.error);
        else for (const auto& e:entries.value)
            append(table,{
                number(e.id()),
                e.userId() ? number(e.userId()) : QString(),
                e.action(),
                e.entityType(),
                e.entityId() ? number(e.entityId()) : QString(),
                e.createdAt()});
        table->resizeColumnsToContents();
    }
    else if (name == tr("Users"))
        populate(table, UserRepository().findAll(), [](const auto& p) {
            return QStringList{number(p.id()),p.fullName(),p.email(),number(p.roleId()),p.isActive()?tr("Active"):tr("Inactive")};
        }, this);
    filterRows(table,table->property("filterText").toString());
}

void MainWindow::editCurrent(bool create)
{
    const auto authorization = m_authorization->requireAdministrator();
    if (!authorization.success) { report(this, authorization.error); return; }
    const QString page = m_tabs->tabText(m_tabs->currentIndex());
    const int id = create ? 0 : selectedId(page);
    if (!create && !id) { report(this,tr("Select a record first.")); return; }
    if (page == tr("Products")) editProduct(id);
    else if (page == tr("Categories")) editCategory(id);
    else if (page == tr("Customers") || page == tr("Suppliers")) editContact(id,page == tr("Suppliers"));
    else if (page == tr("Users")) { if (create) createAccount(); else editAccount(id); }
}

void MainWindow::editCategory(int id)
{
    Category item;
    if (id) {
        auto found = CategoryRepository().findById(id);
        if (!found.success) { report(this,found.error); return; }
        item = found.value;
    }
    Editor e(id?tr("Edit category"):tr("Add category"),this);
    e.field(tr("Name"),item.name()); e.field(tr("Description"),item.description());
    e.choice(tr("Status"),activeOptions(),item.isActive()?1:0);
    while (e.exec() == QDialog::Accepted) {
        CatalogService catalog(*m_authorization);
        if (id) {
            auto r = catalog.updateCategory(id,e.value(tr("Name")),e.value(tr("Description")),e.selected(tr("Status"))==1);
            if (!r.success) { report(this,r.error); continue; }
        } else {
            auto r = catalog.createCategory(e.value(tr("Name")),e.value(tr("Description")),e.selected(tr("Status"))==1);
            if (!r.success) { report(this,r.error); continue; }
        }
        refresh(); return;
    }
}

void MainWindow::editProduct(int id)
{
    Product item;
    if (id) {
        auto found = ProductRepository().findById(id);
        if (!found.success) { report(this,found.error); return; }
        item = found.value;
    }
    auto categories = CategoryRepository().findAll();
    if (!categories.success) { report(this,categories.error); return; }
    QList<QPair<QString,int>> options;
    for (const auto& c : categories.value)
        if (c.isActive() || c.id()==item.categoryId()) options.append({c.name(),c.id()});
    if (options.isEmpty()) { report(this,tr("Create an active category first.")); return; }
    Editor e(id?tr("Edit product"):tr("Add product"),this);
    e.field(tr("SKU"),item.sku()); e.field(tr("Barcode"),item.barcode());
    e.field(tr("Name"),item.name()); e.field(tr("Description"),item.description());
    e.choice(tr("Category"),options,item.categoryId());
    e.field(tr("Purchase price"),money(item.purchasePriceMinor()));
    e.field(tr("Selling price"),money(item.sellingPriceMinor()));
    if (!id) e.field(tr("Initial stock"),QStringLiteral("0"));
    e.field(tr("Low stock threshold"),number(item.lowStockThreshold()));
    e.choice(tr("Status"),activeOptions(),item.isActive()?1:0);
    while (e.exec() == QDialog::Accepted) {
        qlonglong purchase=0,selling=0;
        bool ok1=true,ok2=false;
        const int stock = id ? 0 : e.value(tr("Initial stock")).toInt(&ok1);
        const int threshold = e.value(tr("Low stock threshold")).toInt(&ok2);
        if (!parseMoney(e.value(tr("Purchase price")),purchase) || !parseMoney(e.value(tr("Selling price")),selling) ||
            !ok1 || !ok2 || stock<0 || threshold<0) {
            report(this,tr("Enter nonnegative prices and whole-number stock values.")); continue;
        }
        CatalogService catalog(*m_authorization);
        if (id) {
            auto r = catalog.updateProduct(id,e.value(tr("SKU")),e.value(tr("Barcode")),e.value(tr("Name")),e.value(tr("Description")),
                e.selected(tr("Category")),purchase,selling,threshold,e.selected(tr("Status"))==1);
            if (!r.success) { report(this,r.error); continue; }
        } else {
            auto r = catalog.createProduct(e.value(tr("SKU")),e.value(tr("Barcode")),e.value(tr("Name")),e.value(tr("Description")),
                e.selected(tr("Category")),purchase,selling,stock,threshold,e.selected(tr("Status"))==1);
            if (!r.success) { report(this,r.error); continue; }
        }
        refresh(); return;
    }
}

void MainWindow::editContact(int id, bool supplier)
{
    Customer customer; Supplier vendor;
    if (id && supplier) {
        auto r = SupplierRepository().findById(id);
        if (!r.success) { report(this,r.error); return; } vendor = r.value;
    } else if (id) {
        auto r = CustomerRepository().findById(id);
        if (!r.success) { report(this,r.error); return; } customer = r.value;
    }
    Editor e(supplier?tr("Supplier"):tr("Customer"),this);
    e.field(tr("Name"),supplier?vendor.name():customer.name());
    if (supplier) e.field(tr("Contact person"),vendor.contactPerson());
    e.field(tr("Email"),supplier?vendor.email():customer.email());
    e.field(tr("Phone"),supplier?vendor.phone():customer.phone());
    e.field(tr("Address"),supplier?vendor.address():customer.address());
    e.field(tr("Tax registration"),supplier?vendor.taxRegistrationNumber():customer.taxRegistrationNumber());
    e.field(tr("Notes"),supplier?vendor.notes():customer.notes());
    e.choice(tr("Status"),activeOptions(),(supplier?vendor.isActive():customer.isActive())?1:0);
    while (e.exec() == QDialog::Accepted) {
        const bool active=e.selected(tr("Status"))==1;
        PartyService parties(*m_authorization);
        if (supplier && id) {
            auto r=parties.updateSupplier(id,e.value(tr("Name")),e.value(tr("Contact person")),e.value(tr("Email")),e.value(tr("Phone")),e.value(tr("Address")),e.value(tr("Tax registration")),e.value(tr("Notes")),active);
            if (!r.success) { report(this,r.error); continue; }
        } else if (supplier) {
            auto r=parties.createSupplier(e.value(tr("Name")),e.value(tr("Contact person")),e.value(tr("Email")),e.value(tr("Phone")),e.value(tr("Address")),e.value(tr("Tax registration")),e.value(tr("Notes")),active);
            if (!r.success) { report(this,r.error); continue; }
        } else if (id) {
            auto r=parties.updateCustomer(id,e.value(tr("Name")),e.value(tr("Email")),e.value(tr("Phone")),e.value(tr("Address")),e.value(tr("Tax registration")),e.value(tr("Notes")),active);
            if (!r.success) { report(this,r.error); continue; }
        } else {
            auto r=parties.createCustomer(e.value(tr("Name")),e.value(tr("Email")),e.value(tr("Phone")),e.value(tr("Address")),e.value(tr("Tax registration")),e.value(tr("Notes")),active);
            if (!r.success) { report(this,r.error); continue; }
        }
        refresh(); return;
    }
}

void MainWindow::createAccount()
{
    const auto authorization = m_authorization->requireAdministrator();
    if (!authorization.success) { report(this, authorization.error); return; }
    AccountService accounts(*m_authorization);
    auto roles=accounts.findRoles();
    if (!roles.success) { report(this,roles.error); return; }
    QList<QPair<QString,int>> options;
    for (const auto& role : roles.value) options.append({role.name(),role.id()});
    Editor e(tr("Create user"),this);
    e.field(tr("Full name")); e.field(tr("Email")); e.field(tr("Password"),{},true);
    e.choice(tr("Role"),options,0);
    while (e.exec() == QDialog::Accepted) {
        RepositoryResult<int> r;
        const auto adminRole =
            RoleRepository().findByName(QStringLiteral("ADMIN"));
        if (!adminRole.success) {
            report(this, adminRole.error);
            continue;
        }
        if (e.selected(tr("Role")) == adminRole.value.id()) {
            AccountService accounts(*m_authorization);
            r=accounts.createAdministrator(e.value(tr("Full name")),e.value(tr("Email")),e.secret(tr("Password")),true);
        } else {
            AccountService accounts(*m_authorization);
            r=accounts.createEmployee(e.value(tr("Full name")),e.value(tr("Email")),e.secret(tr("Password")),true);
        }
        if (!r.success) { report(this,r.error); continue; }
        refresh(); return;
    }
}

void MainWindow::documentAction(const QString& action)
{
    const QString page=m_tabs->tabText(m_tabs->currentIndex());
    const int id=selectedId(page);
    if (!id) { report(this,tr("Select a record first.")); return; }
    if (action==QStringLiteral("void-credit")) {
        const auto authorization = m_authorization->requireAdministrator();
        if (!authorization.success) { report(this, authorization.error); return; }
        if (QMessageBox::question(this,tr("Void credit note"),tr("Void the selected credit note?"))!=QMessageBox::Yes) return;
        auto r=DocumentService(*m_authorization).voidCreditNote(id,m_user.id());
        if (!r.success) report(this,r.error); else refresh();
        return;
    }
    const bool invoice=action==QStringLiteral("invoice");
    const bool credit=action==QStringLiteral("credit");
    const bool refund=action==QStringLiteral("refund");
    const bool purchase=action==QStringLiteral("purchase-payment");
    if (credit || refund || purchase) {
        const auto authorization = m_authorization->requireAdministrator();
        if (!authorization.success) { report(this, authorization.error); return; }
    } else {
        const auto authorization = m_authorization->requireAuthenticated();
        if (!authorization.success) { report(this, authorization.error); return; }
    }
    const QString title=invoice?tr("Issue invoice"):credit?tr("Credit entire invoice"):refund?tr("Record refund"):tr("Record payment");
    const QString prefix=invoice?QStringLiteral("INV-"):credit?QStringLiteral("CN-"):refund?QStringLiteral("REF-"):QStringLiteral("PAY-");
    qlonglong defaultAmount=0;
    if (invoice || action==QStringLiteral("sale-payment")) {
        auto r=SalesRepository().findById(id);
        if (!r.success) { report(this,r.error); return; }
        if (r.value.status()!=QStringLiteral("COMPLETED")) { report(this,tr("Select a completed sale.")); return; }
        defaultAmount=r.value.totalMinor();
    } else if (purchase) {
        auto r=PurchaseRepository().findById(id);
        if (!r.success) { report(this,r.error); return; }
        if (r.value.status()!=QStringLiteral("RECEIVED")) { report(this,tr("Select a received purchase.")); return; }
        defaultAmount=r.value.totalMinor();
    } else if (refund) {
        auto r=PaymentRepository().findById(id);
        if (!r.success) { report(this,r.error); return; }
        if (r.value.status()!=QStringLiteral("COMPLETED")) { report(this,tr("Select a completed payment.")); return; }
        defaultAmount=r.value.amountMinor();
    }
    Editor e(title,this);
    e.field(tr("Reference"),prefix+QUuid::createUuid().toString(QUuid::WithoutBraces).left(12).toUpper());
    const QString today=QDate::currentDate().toString(Qt::ISODate);
    e.field(tr("Date (YYYY-MM-DD)"),today);
    if (invoice) e.field(tr("Due date (optional)"));
    if (credit) e.field(tr("Reason"));
    if (!invoice && !credit) {
        e.field(tr("Amount"),money(defaultAmount));
        e.choice(tr("Method"),{{QStringLiteral("CASH"),1},{QStringLiteral("CARD"),2},
            {QStringLiteral("BANK_TRANSFER"),3},{QStringLiteral("OTHER"),4}},1);
    }
    e.field(tr("Notes"));
    while (e.exec()==QDialog::Accepted) {
        const QString date=e.value(tr("Date (YYYY-MM-DD)"));
        const QString due=invoice?e.value(tr("Due date (optional)")):QString();
        if (!QDate::fromString(date,Qt::ISODate).isValid() ||
            (!due.isEmpty() && !QDate::fromString(due,Qt::ISODate).isValid())) {
            report(this,tr("Enter a valid date in YYYY-MM-DD format.")); continue;
        }
        const QString ref=e.value(tr("Reference")), notes=e.value(tr("Notes"));
        RepositoryResult<int> result;
        if (invoice) result=DocumentService(*m_authorization).issueInvoice(id,ref,date,due,notes,m_user.id());
        else if (credit) {
            if (QMessageBox::question(this,title,tr("Issue a credit for the full invoice value?"))!=QMessageBox::Yes) continue;
            result=DocumentService(*m_authorization).creditEntireInvoice(id,ref,date,e.value(tr("Reason")),m_user.id());
        } else {
            qlonglong amount=0;
            if (!parseMoney(e.value(tr("Amount")),amount) || amount<=0) {
                report(this,tr("Enter a positive amount.")); continue;
            }
            const QStringList methods={QStringLiteral("CASH"),QStringLiteral("CARD"),QStringLiteral("BANK_TRANSFER"),QStringLiteral("OTHER")};
            const QString method=methods.value(e.selected(tr("Method"))-1);
            if (refund) {
                // Refunds require a reason.
                result=DocumentService(*m_authorization).recordRefund(id,ref,amount,method,notes,date,m_user.id());
            } else {
                result=DocumentService(*m_authorization).recordPayment(purchase?0:id,purchase?id:0,ref,amount,method,date,notes,m_user.id());
            }
        }
        if (!result.success) { report(this,result.error); continue; }
        refresh(); return;
    }
}


void MainWindow::adjustStock()
{
    const auto authorization = m_authorization->requireAdministrator();
    if (!authorization.success) { report(this, authorization.error); return; }
    const int id=selectedId(tr("Products"));
    if (!id) { report(this,tr("Select a product first.")); return; }
    Editor e(tr("Adjust stock"),this);
    e.field(tr("Quantity change"),QStringLiteral("0"));
    e.field(tr("Reason"));
    while (e.exec()==QDialog::Accepted) {
        bool ok=false;
        const int change=e.value(tr("Quantity change")).toInt(&ok);
        if (!ok || change==0 || change==std::numeric_limits<int>::min()) {
            report(this,tr("Enter a nonzero whole-number change.")); continue;
        }
        if (QMessageBox::question(this,tr("Confirm adjustment"),tr("Apply this stock adjustment as administrator?"))!=QMessageBox::Yes) continue;
        InventoryService inventory(*m_authorization);
        auto r=inventory.requestAdjustment(
            id,
            change,
            e.value(tr("Reason")));
        if (!r.success) { report(this,r.error); continue; }
        refresh(); return;
    }
}

void MainWindow::editAccount(int id)
{
    const auto authorization = m_authorization->requireAdministrator();
    if (!authorization.success) { report(this, authorization.error); return; }
    auto user=UserRepository().findById(id);
    auto roles=RoleRepository().findAll();
    if (!user.success || !roles.success) { report(this,user.success?roles.error:user.error); return; }
    QList<QPair<QString,int>> options;
    for (const auto& role:roles.value) options.append({role.name(),role.id()});
    Editor e(tr("Edit user"),this);
    e.field(tr("Full name"),user.value.fullName()); e.field(tr("Email"),user.value.email());
    e.choice(tr("Role"),options,user.value.roleId());
    e.choice(tr("Status"),activeOptions(),user.value.isActive()?1:0);
    while (e.exec()==QDialog::Accepted) {
        if (id==m_user.id() && (e.selected(tr("Status"))!=1 || e.selected(tr("Role"))!=user.value.roleId())) {
            report(this,tr("You cannot deactivate or change the role of your signed-in account.")); continue;
        }
        AccountService accounts(*m_authorization);
        auto r=accounts.updateAccount(id,e.value(tr("Full name")),e.value(tr("Email")),
            e.selected(tr("Role")),e.selected(tr("Status"))==1);
        if (!r.success) { report(this,r.error); continue; }
        refresh(); return;
    }
}
void MainWindow::resetAccountPassword()
{
    const auto authorization = m_authorization->requireAdministrator();
    if (!authorization.success) { report(this, authorization.error); return; }
    const int id=selectedId(tr("Users"));
    if (!id) { report(this,tr("Select a user first.")); return; }
    Editor e(tr("Reset password"),this);
    e.field(tr("New password"),{},true); e.field(tr("Confirm password"),{},true);
    while (e.exec()==QDialog::Accepted) {
        if (e.secret(tr("New password"))!=e.secret(tr("Confirm password"))) {
            report(this,tr("Passwords do not match.")); continue;
        }
        AccountService accounts(*m_authorization);
        auto r=accounts.resetPassword(id,e.secret(tr("New password")));
        if (!r.success) { report(this,r.error); continue; }
        QMessageBox::information(this,tr("Account"),tr("Password reset.")); return;
    }
}

} // namespace smartstock