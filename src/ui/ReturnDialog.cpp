#include "smartstock/ui/ReturnDialog.h"
#include "smartstock/services/ReturnService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/repositories/SalesRepository.h"
#include "smartstock/repositories/PurchaseRepository.h"
#include "smartstock/repositories/ProductRepository.h"
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QComboBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QUuid>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace smartstock {
bool showReturnDialog(bool purchase,int sourceId,int userId,
    AuthorizationService& authorization,QWidget* parent)
{
    struct Item { int id; int quantity; int product; };
    QList<Item> items;
    QString error;
    if (purchase) {
        auto r=PurchaseRepository().findItemsByPurchaseId(sourceId);
        if (!r.success) error=r.error;
        for (const auto& i:r.value) items.append({i.id(),i.quantity(),i.productId()});
    } else {
        auto r=SalesRepository().findItemsBySaleId(sourceId);
        if (!r.success) error=r.error;
        for (const auto& i:r.value) items.append({i.id(),i.quantity(),i.productId()});
    }
    if (!error.isEmpty() || items.isEmpty()) {
        QMessageBox::warning(parent,QObject::tr("Return"),error.isEmpty()?QObject::tr("No items found."):error); return false;
    }
    QDialog dialog(parent);
    dialog.setWindowTitle(purchase?QObject::tr("Return to supplier"):QObject::tr("Return from customer"));
    dialog.resize(560,440);
    auto* layout=new QVBoxLayout(&dialog);
    auto* form=new QFormLayout;
    auto* reference=new QLineEdit((purchase?QStringLiteral("PR-"):QStringLiteral("SR-"))+
        QUuid::createUuid().toString(QUuid::WithoutBraces).left(12).toUpper(),&dialog);
    auto* reason=new QLineEdit(&dialog);
    auto* product=new QComboBox(&dialog);
    for (const auto& i:items) {
        auto p=ProductRepository().findById(i.product);
        product->addItem((p.success?p.value.name():QString::number(i.product))+QStringLiteral(" · #")+QString::number(i.id),i.id);
    }
    auto* qty=new QSpinBox(&dialog);
    auto setMax=[&](int index) { if (index>=0 && index<items.size()) qty->setRange(1,items[index].quantity); };
    QObject::connect(product,&QComboBox::currentIndexChanged,&dialog,setMax);
    setMax(0);
    form->addRow(QObject::tr("Reference"),reference);
    form->addRow(QObject::tr("Reason"),reason);
    form->addRow(QObject::tr("Original item"),product);
    form->addRow(QObject::tr("Quantity"),qty);
    layout->addLayout(form);
    auto* actions=new QHBoxLayout;
    auto* add=new QPushButton(QObject::tr("Add item"),&dialog);
    auto* remove=new QPushButton(QObject::tr("Remove selected"),&dialog);
    actions->addWidget(add); actions->addWidget(remove); actions->addStretch();
    layout->addLayout(actions);
    auto* table=new QTableWidget(0,2,&dialog);
    table->setHorizontalHeaderLabels({QObject::tr("Original item"),QObject::tr("Quantity")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table);
    QList<ReturnLine> lines;
    QObject::connect(add,&QPushButton::clicked,&dialog,[&] {
        int id=product->currentData().toInt();
        for (const auto& line:lines) if (line.sourceItemId==id) {
            QMessageBox::warning(&dialog,QObject::tr("Return"),QObject::tr("This item is already selected.")); return;
        }
        lines.append({id,qty->value()});
        int row=table->rowCount(); table->insertRow(row);
        table->setItem(row,0,new QTableWidgetItem(product->currentText()));
        table->setItem(row,1,new QTableWidgetItem(QString::number(qty->value())));
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&] {
        int row=table->currentRow();
        if (row>=0) { lines.removeAt(row); table->removeRow(row); }
    });
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Save)->setText(QObject::tr("Complete return"));
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&] {
        if (lines.isEmpty()) { QMessageBox::warning(&dialog,QObject::tr("Return"),QObject::tr("Add at least one item.")); return; }
        if (QMessageBox::question(&dialog,QObject::tr("Confirm return"),purchase?
            QObject::tr("Complete this return and remove stock?"):QObject::tr("Complete this return and restore stock?"))!=QMessageBox::Yes) return;
        auto result=ReturnService(authorization).complete(purchase,sourceId,userId,reference->text(),
            QDate::currentDate().toString(Qt::ISODate),reason->text(),lines);
        if (!result.success) { QMessageBox::warning(&dialog,QObject::tr("Return"),result.error); return; }
        dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
