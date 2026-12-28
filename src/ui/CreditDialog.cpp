#include "smartstock/ui/CreditDialog.h"
#include "smartstock/services/DocumentService.h"
#include "smartstock/services/AuthorizationService.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QUuid>
#include <QVBoxLayout>

namespace smartstock {
bool showCreditDialog(int invoiceId,int userId,AuthorizationService& authorization,QWidget* parent)
{
    const auto authorized = authorization.requireAdministrator();
    if (!authorized.success) {
        QMessageBox::warning(parent,QObject::tr("Credit note"),authorized.error);
        return false;
    }
    const auto items=InvoiceRepository().findItemsByInvoiceId(invoiceId);
    if (!items.success || items.value.empty()) {
        QMessageBox::warning(parent,QObject::tr("Credit note"),items.success?QObject::tr("Invoice has no items."):items.error);
        return false;
    }
    QDialog dialog(parent);
    dialog.setWindowTitle(QObject::tr("Issue credit note"));
    dialog.resize(560,420);
    auto* layout=new QVBoxLayout(&dialog);
    auto* form=new QFormLayout;
    auto* reference=new QLineEdit(QStringLiteral("CN-")+QUuid::createUuid().toString(QUuid::WithoutBraces).left(12).toUpper(),&dialog);
    auto* reason=new QLineEdit(&dialog);
    form->addRow(QObject::tr("Reference"),reference);
    form->addRow(QObject::tr("Reason"),reason);
    layout->addLayout(form);
    auto* table=new QTableWidget(int(items.value.size()),3,&dialog);
    table->setHorizontalHeaderLabels({QObject::tr("Item"),QObject::tr("Original quantity"),QObject::tr("Credit quantity")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setStretchLastSection(true);
    QList<QSpinBox*> quantities;
    int row=0;
    for (const auto& item:items.value) {
        table->setItem(row,0,new QTableWidgetItem(item.productDescription()));
        table->setItem(row,1,new QTableWidgetItem(QString::number(item.quantity())));
        auto* qty=new QSpinBox(table);
        qty->setRange(0,item.quantity());
        table->setCellWidget(row,2,qty);
        quantities.append(qty); ++row;
    }
    layout->addWidget(table);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Save)->setText(QObject::tr("Issue credit"));
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&] {
        QList<CreditLine> lines;
        for (int i=0;i<quantities.size();++i)
            if (quantities[i]->value()>0) lines.append({items.value[i].id(),quantities[i]->value()});
        if (lines.isEmpty() || reason->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog,QObject::tr("Credit note"),QObject::tr("Enter a reason and at least one quantity.")); return;
        }
        if (QMessageBox::question(&dialog,QObject::tr("Credit note"),QObject::tr("Issue this credit note?"))!=QMessageBox::Yes) return;
        auto result=DocumentService(authorization).creditItems(invoiceId,reference->text(),QDate::currentDate().toString(Qt::ISODate),reason->text(),userId,lines);
        if (!result.success) { QMessageBox::warning(&dialog,QObject::tr("Credit note"),result.error); return; }
        dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
