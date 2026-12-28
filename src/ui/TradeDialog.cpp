#include "smartstock/ui/TradeDialog.h"
#include "smartstock/services/TradeService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/repositories/ProductRepository.h"
#include "smartstock/repositories/CustomerRepository.h"
#include "smartstock/repositories/SupplierRepository.h"
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <limits>

namespace smartstock {
namespace {
QString amount(qlonglong n) { return QStringLiteral("%1.%2").arg(n/100).arg(n%100,2,10,QLatin1Char('0')); }
bool minor(const QString& s, qlonglong& n)
{
    static const QRegularExpression re(QStringLiteral("^([0-9]{1,12})(?:\\.([0-9]{1,2}))?$"));
    const auto m=re.match(s.trimmed());
    if (!m.hasMatch()) return false;
    n=m.captured(1).toLongLong()*100 + m.captured(2).leftJustified(2,QLatin1Char('0')).toInt();
    return true;
}
}
TradeDialog::TradeDialog(bool purchase, int userId,
    AuthorizationService& authorization, QWidget* parent)
    : QDialog(parent), m_authorization(authorization)
{
    setWindowTitle(purchase?tr("Receive purchase"):tr("Complete sale"));
    resize(760,560);
    auto* layout=new QVBoxLayout(this);
    auto* form=new QFormLayout;
    auto* reference=new QLineEdit((purchase?QStringLiteral("PO-"):QStringLiteral("SALE-"))+
        QUuid::createUuid().toString(QUuid::WithoutBraces).left(12).toUpper(),this);
    auto* party=new QComboBox(this);
    QString error;
    if (purchase) {
        const auto list=SupplierRepository().findAll();
        if (!list.success) error=list.error;
        for (const auto& s : list.value) if (s.isActive()) party->addItem(s.name(),s.id());
    } else {
        party->addItem(tr("Walk-in customer"),0);
        const auto list=CustomerRepository().findAll();
        if (!list.success) error=list.error;
        for (const auto& c : list.value) if (c.isActive()) party->addItem(c.name(),c.id());
    }
    auto* date=new QDateEdit(QDate::currentDate(),this);
    date->setCalendarPopup(true);
    auto* notes=new QLineEdit(this);
    form->addRow(tr("Reference"),reference);
    form->addRow(purchase?tr("Supplier"):tr("Customer"),party);
    form->addRow(tr("Date"),date);
    form->addRow(tr("Notes"),notes);
    layout->addLayout(form);
    auto* product=new QComboBox(this);
    const auto products=ProductRepository().findAll();
    if (!products.success) error=products.error;
    for (const auto& p : products.value) if (p.isActive())
        product->addItem(p.sku()+QStringLiteral(" — ")+p.name(),p.id());
    auto* quantity=new QSpinBox(this); quantity->setRange(1,1000000);
    auto* price=new QLineEdit(this);
    auto* tax=new QLineEdit(QStringLiteral("0"),this);
    auto* discount=new QLineEdit(QStringLiteral("0"),this);
    auto* itemForm=new QFormLayout;
    itemForm->addRow(tr("Product"),product);
    itemForm->addRow(tr("Quantity"),quantity);
    itemForm->addRow(tr("Unit price"),price);
    itemForm->addRow(tr("Tax %"),tax);
    itemForm->addRow(tr("Line discount"),discount);
    layout->addLayout(itemForm);
    auto setPrice=[=](int) {
        const int id=product->currentData().toInt();
        for (const auto& p : products.value) if (p.id()==id) {
            price->setText(amount(purchase?p.purchasePriceMinor():p.sellingPriceMinor())); return;
        }
    };
    connect(product,&QComboBox::currentIndexChanged,this,setPrice);
    setPrice(0);
    auto* add=new QPushButton(tr("Add item"),this);
    auto* remove=new QPushButton(tr("Remove selected"),this);
    auto* actions=new QHBoxLayout;
    actions->addWidget(add); actions->addWidget(remove); actions->addStretch();
    layout->addLayout(actions);
    auto* table=new QTableWidget(0,5,this);
    table->setHorizontalHeaderLabels({tr("Product"),tr("Quantity"),tr("Unit price"),tr("Tax %"),tr("Discount")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table);

    connect(add,&QPushButton::clicked,this,[this,product,quantity,price,tax,discount,table] {
        qlonglong unit=0,rate=0,off=0;
        if (!product->currentData().isValid() || !minor(price->text(),unit) ||
            !minor(tax->text(),rate) || rate>10000 || !minor(discount->text(),off) ||
            unit>std::numeric_limits<qlonglong>::max()/quantity->value() ||
            off>unit*quantity->value()) {
            QMessageBox::warning(this,tr("Item"),tr("Check the product, price, tax and discount.")); return;
        }
        m_lines.append({product->currentData().toInt(),quantity->value(),unit,int(rate),off});
        const int row=table->rowCount(); table->insertRow(row);
        const QStringList cells={product->currentText(),QString::number(quantity->value()),amount(unit),amount(rate),amount(off)};
        for(int i=0;i<cells.size();++i) table->setItem(row,i,new QTableWidgetItem(cells[i]));
    });
    connect(remove,&QPushButton::clicked,this,[this,table] {
        const int row=table->currentRow();
        if (row>=0) { m_lines.removeAt(row); table->removeRow(row); }
    });
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,this);
    buttons->button(QDialogButtonBox::Save)->setText(purchase?tr("Receive purchase"):tr("Complete sale"));
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,this,[this,purchase,userId,party,reference,date,notes] {
        if (m_lines.isEmpty() || (purchase && !party->currentData().isValid())) {
            QMessageBox::warning(this,tr("Document"),tr("Select a party and add at least one item.")); return;
        }
        if (QMessageBox::question(this,tr("Confirm"),purchase?tr("Receive this purchase and increase stock?"):
            tr("Complete this sale and deduct stock?"))!=QMessageBox::Yes) return;
        TradeService service(m_authorization);
        const auto result=purchase
            ? service.receivePurchase(reference->text(),party->currentData().toInt(),userId,date->date().toString(Qt::ISODate),m_lines,notes->text())
            : service.postSale(reference->text(),party->currentData().toInt(),userId,date->date().toString(Qt::ISODate),m_lines,notes->text());
        if (!result.success) { QMessageBox::warning(this,tr("Document"),result.error); return; }
        accept();
    });
    if (!error.isEmpty()) QMessageBox::warning(this,tr("Document"),error);
}
}
