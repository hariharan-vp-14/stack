#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/InvoiceRepository.h"
#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <limits>
#include <utility>

namespace smartstock {
namespace {
bool validInvoiceTotals(
    qlonglong subtotal,
    qlonglong tax,
    qlonglong discount,
    qlonglong total)
{
    constexpr qlonglong max = std::numeric_limits<qlonglong>::max();
    if (subtotal < 0 || tax < 0 || discount < 0 || total < 0 ||
        discount > subtotal) {
        return false;
    }
    const qlonglong net = subtotal - discount;
    return tax <= max - net && total == net + tax;
}

bool calculateLineTotal(
    int quantity,
    qlonglong unitPrice,
    qlonglong discount,
    qlonglong& lineTotal)
{
    constexpr qlonglong max = std::numeric_limits<qlonglong>::max();
    if (quantity <= 0 || unitPrice < 0 || discount < 0 ||
        unitPrice > max / quantity) {
        return false;
    }
    const qlonglong gross = unitPrice * quantity;
    if (discount > gross) {
        return false;
    }
    lineTotal = gross - discount;
    return true;
}
}

InvoiceRepository::InvoiceRepository(QString c):m_connectionName(std::move(c)){}

bool InvoiceRepository::validateStatus(const QString&s,QString&e)const{
 const QString v=s.trimmed().toUpper();
 if(v!="DRAFT"&&v!="ISSUED"&&v!="PAID"&&v!="PARTIALLY_PAID"&&v!="OVERDUE"&&v!="VOIDED"&&v!="CANCELLED"){e="Invoice status is invalid.";return false;}return true;
}
QString InvoiceRepository::rollbackFailure(QSqlDatabase&d,const QString&e)const{QString error;if(!rollbackRepositorySavepoint(d,error))return e+" Rollback failed: "+error;return e;}

Invoice InvoiceRepository::invoiceFromQuery(const QSqlQuery&q)const{return Invoice(q.value(0).toInt(),q.value(1).toString(),q.value(2).toInt(),q.value(3).isNull()?0:q.value(3).toInt(),q.value(4).toString(),q.value(5).isNull()?QString():q.value(5).toString(),q.value(6).toString(),q.value(7).toLongLong(),q.value(8).toLongLong(),q.value(9).toLongLong(),q.value(10).toLongLong(),q.value(11).isNull()?QString():q.value(11).toString(),q.value(12).toString(),q.value(13).toString());}
InvoiceItem InvoiceRepository::itemFromQuery(const QSqlQuery&q)const{return InvoiceItem(q.value(0).toInt(),q.value(1).toInt(),q.value(2).isNull()?0:q.value(2).toInt(),q.value(3).isNull()?0:q.value(3).toInt(),q.value(4).toString(),q.value(5).toInt(),q.value(6).toLongLong(),q.value(7).toInt(),q.value(8).toLongLong(),q.value(9).toLongLong(),q.value(10).toString());}

RepositoryResult<int>InvoiceRepository::createInvoice(const QString&number,int saleId,const QString&issueDate,const QString&dueDate,const QString&status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong total,const QString&notes){
 QString e;if(number.trimmed().isEmpty())return RepositoryResult<int>::failureResult("Invoice number is required.");if(saleId<=0)return RepositoryResult<int>::failureResult("Sale ID must be greater than zero.");if(issueDate.trimmed().isEmpty())return RepositoryResult<int>::failureResult("Issue date is required.");if(!validateStatus(status,e))return RepositoryResult<int>::failureResult(e);if(!validInvoiceTotals(subtotal,tax,discount,total))return RepositoryResult<int>::failureResult("Invalid invoice totals.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);if(!d.isValid()||!d.isOpen())return RepositoryResult<int>::failureResult("Invoice repository database connection is not open.");
 QSqlQuery sale(d);sale.prepare("SELECT customer_id,status,subtotal_minor,tax_minor,discount_minor,total_minor FROM sales WHERE id=:id");sale.bindValue(":id",saleId);if(!sale.exec()||!sale.next())return RepositoryResult<int>::failureResult("The referenced sale does not exist.");if(sale.value(1).toString()!=QStringLiteral("COMPLETED"))return RepositoryResult<int>::failureResult("Invoice requires a completed sale.");if(subtotal!=sale.value(2).toLongLong()||tax!=sale.value(3).toLongLong()||discount!=sale.value(4).toLongLong()||total!=sale.value(5).toLongLong())return RepositoryResult<int>::failureResult("Invoice totals must match the sale totals.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<int>::failureResult("Failed to start invoice transaction.");
 QSqlQuery q(d);q.prepare("INSERT INTO invoices(invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes) VALUES(:number,:sale,:customer,:issue,:due,:status,:subtotal,:tax,:discount,:total,:notes)");
 q.bindValue(":number",number.trimmed());q.bindValue(":sale",saleId);q.bindValue(":customer",sale.value(0).isNull()?QVariant():sale.value(0));q.bindValue(":issue",issueDate.trimmed());q.bindValue(":due",dueDate.trimmed().isEmpty()?QVariant():dueDate.trimmed());q.bindValue(":status",status.trimmed().toUpper());q.bindValue(":subtotal",subtotal);q.bindValue(":tax",tax);q.bindValue(":discount",discount);q.bindValue(":total",total);q.bindValue(":notes",notes.trimmed().isEmpty()?QVariant():notes.trimmed());
 if(!q.exec()){QString x=q.lastError().text();if(x.contains("UNIQUE",Qt::CaseInsensitive))x="An invoice with that number or sale already exists.";return RepositoryResult<int>::failureResult(rollbackFailure(d,x));}if(!releaseRepositorySavepoint(d))return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit invoice transaction."));
 return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<Invoice>InvoiceRepository::findById(int id)const{if(id<=0)return RepositoryResult<Invoice>::failureResult("Invoice ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes,created_at,updated_at FROM invoices WHERE id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<Invoice>::failureResult("Failed to retrieve invoice: "+q.lastError().text());if(!q.next())return RepositoryResult<Invoice>::failureResult("Invoice was not found.");return RepositoryResult<Invoice>::successResult(invoiceFromQuery(q));}
RepositoryResult<std::vector<Invoice>>InvoiceRepository::findAll()const{QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);if(!q.exec("SELECT id,invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes,created_at,updated_at FROM invoices ORDER BY id"))return RepositoryResult<std::vector<Invoice>>::failureResult("Failed to retrieve invoices: "+q.lastError().text());std::vector<Invoice>v;while(q.next())v.push_back(invoiceFromQuery(q));return RepositoryResult<std::vector<Invoice>>::successResult(std::move(v));}
RepositoryResult<std::vector<Invoice>>InvoiceRepository::findBySaleId(int id)const{if(id<=0)return RepositoryResult<std::vector<Invoice>>::failureResult("Sale ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes,created_at,updated_at FROM invoices WHERE sale_id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<std::vector<Invoice>>::failureResult("Failed: "+q.lastError().text());std::vector<Invoice>v;while(q.next())v.push_back(invoiceFromQuery(q));return RepositoryResult<std::vector<Invoice>>::successResult(std::move(v));}
RepositoryResult<std::vector<Invoice>>InvoiceRepository::findByCustomerId(int id)const{if(id<=0)return RepositoryResult<std::vector<Invoice>>::failureResult("Customer ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes,created_at,updated_at FROM invoices WHERE customer_id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<std::vector<Invoice>>::failureResult("Failed: "+q.lastError().text());std::vector<Invoice>v;while(q.next())v.push_back(invoiceFromQuery(q));return RepositoryResult<std::vector<Invoice>>::successResult(std::move(v));}
RepositoryResult<std::vector<Invoice>>InvoiceRepository::findByStatus(const QString&status)const{QString e;if(!validateStatus(status,e))return RepositoryResult<std::vector<Invoice>>::failureResult(e);QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,invoice_number,sale_id,customer_id,issue_date,due_date,status,subtotal_minor,tax_minor,discount_minor,total_minor,notes,created_at,updated_at FROM invoices WHERE status=:status");q.bindValue(":status",status.trimmed().toUpper());if(!q.exec())return RepositoryResult<std::vector<Invoice>>::failureResult("Failed: "+q.lastError().text());std::vector<Invoice>v;while(q.next())v.push_back(invoiceFromQuery(q));return RepositoryResult<std::vector<Invoice>>::successResult(std::move(v));}
RepositoryResult<std::vector<InvoiceItem>>InvoiceRepository::findItemsByInvoiceId(int id)const{if(id<=0)return RepositoryResult<std::vector<InvoiceItem>>::failureResult("Invoice ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,invoice_id,sale_item_id,product_id,product_description,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor,created_at FROM invoice_items WHERE invoice_id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<std::vector<InvoiceItem>>::failureResult("Failed: "+q.lastError().text());std::vector<InvoiceItem>v;while(q.next())v.push_back(itemFromQuery(q));return RepositoryResult<std::vector<InvoiceItem>>::successResult(std::move(v));}

RepositoryResult<void>InvoiceRepository::updateInvoice(int id,const QString&number,int customerId,const QString&issueDate,const QString&dueDate,const QString&status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong total,const QString&notes){
 if(id<=0)return RepositoryResult<void>::failureResult("Invoice ID must be greater than zero.");QString e;if(number.trimmed().isEmpty()||issueDate.trimmed().isEmpty()||!validateStatus(status,e)||!validInvoiceTotals(subtotal,tax,discount,total))return RepositoryResult<void>::failureResult(e.isEmpty()?QStringLiteral("Invalid invoice data."):e);
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);if(!d.isValid()||!d.isOpen())return RepositoryResult<void>::failureResult("Invoice repository database connection is not open.");
 QSqlQuery existing(d);existing.prepare("SELECT sale_id,customer_id,status FROM invoices WHERE id=:id");existing.bindValue(":id",id);if(!existing.exec()||!existing.next())return RepositoryResult<void>::failureResult("Invoice was not found.");
 QSqlQuery saleTotals(d);saleTotals.prepare("SELECT subtotal_minor,tax_minor,discount_minor,total_minor FROM sales WHERE id=:sale");
 saleTotals.bindValue(":sale",existing.value(0).toInt());
 if(!saleTotals.exec()||!saleTotals.next())return RepositoryResult<void>::failureResult("The referenced sale does not exist.");
 if(existing.value(2).toString()==QStringLiteral("DRAFT") &&
    (subtotal!=saleTotals.value(0).toLongLong()||
     tax!=saleTotals.value(1).toLongLong()||
     discount!=saleTotals.value(2).toLongLong()||
     total!=saleTotals.value(3).toLongLong())){
    return RepositoryResult<void>::failureResult("Invoice totals must match the sale totals.");
 }
 if(customerId!=0){
  QSqlQuery sale(d);sale.prepare("SELECT customer_id FROM sales WHERE id=:sale");sale.bindValue(":sale",existing.value(0).toInt());if(!sale.exec()||!sale.next())return RepositoryResult<void>::failureResult("The referenced sale does not exist.");if(sale.value(0).isNull()||sale.value(0).toInt()!=customerId)return RepositoryResult<void>::failureResult("Invoice customer does not match the sale.");
 }
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start invoice update transaction.");
 QSqlQuery q(d);q.prepare("UPDATE invoices SET invoice_number=:number,customer_id=:customer,issue_date=:issue,due_date=:due,status=:status,subtotal_minor=:subtotal,tax_minor=:tax,discount_minor=:discount,total_minor=:total,notes=:notes,updated_at=:updated WHERE id=:id");
 q.bindValue(":number",number.trimmed());q.bindValue(":customer",customerId<=0?QVariant():QVariant(customerId));q.bindValue(":issue",issueDate.trimmed());q.bindValue(":due",dueDate.trimmed().isEmpty()?QVariant():dueDate.trimmed());q.bindValue(":status",status.trimmed().toUpper());q.bindValue(":subtotal",subtotal);q.bindValue(":tax",tax);q.bindValue(":discount",discount);q.bindValue(":total",total);q.bindValue(":notes",notes.trimmed().isEmpty()?QVariant():notes.trimmed());q.bindValue(":updated",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));q.bindValue(":id",id);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to update invoice: "+q.lastError().text()));if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Invoice was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit invoice update transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<int>InvoiceRepository::addInvoiceItem(int invoiceId,int saleItemId,int productId,const QString&description,int quantity,qlonglong unitPrice,int taxRate,qlonglong discount){
 qlonglong lineTotal=0;if(invoiceId<=0||description.trimmed().isEmpty()||taxRate<0||taxRate>10000||!calculateLineTotal(quantity,unitPrice,discount,lineTotal))return RepositoryResult<int>::failureResult("Invalid invoice item data.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery inv(d);inv.prepare("SELECT sale_id,status FROM invoices WHERE id=:id");inv.bindValue(":id",invoiceId);if(!inv.exec()||!inv.next())return RepositoryResult<int>::failureResult("Invoice was not found.");if(inv.value(1).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<int>::failureResult("Invoice items require a draft invoice.");
 if(saleItemId!=0){QSqlQuery si(d);si.prepare("SELECT sale_id,product_id,unit_selling_price_minor FROM sale_items WHERE id=:id");si.bindValue(":id",saleItemId);if(!si.exec()||!si.next())return RepositoryResult<int>::failureResult("The referenced sale item does not exist.");if(si.value(0).toInt()!=inv.value(0).toInt())return RepositoryResult<int>::failureResult("Invoice item does not match the invoice sale.");if(productId!=0&&si.value(1).toInt()!=productId)return RepositoryResult<int>::failureResult("Invoice item product does not match the sale item.");if(si.value(2).toLongLong()!=unitPrice)return RepositoryResult<int>::failureResult("Invoice item unit price does not match the sale item.");}
 if(!beginRepositorySavepoint(d))return RepositoryResult<int>::failureResult("Failed to start invoice item transaction.");
 QSqlQuery q(d);q.prepare("INSERT INTO invoice_items(invoice_id,sale_item_id,product_id,product_description,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor) VALUES(:invoice,:saleitem,:product,:description,:quantity,:unit,:tax,:discount,:line)");
 q.bindValue(":invoice",invoiceId);q.bindValue(":saleitem",saleItemId==0?QVariant():QVariant(saleItemId));q.bindValue(":product",productId<=0?QVariant():QVariant(productId));q.bindValue(":description",description.trimmed());q.bindValue(":quantity",quantity);q.bindValue(":unit",unitPrice);q.bindValue(":tax",taxRate);q.bindValue(":discount",discount);q.bindValue(":line",lineTotal);
 if(!q.exec())return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to add invoice item: "+q.lastError().text()));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit invoice item transaction."));
 return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<void>InvoiceRepository::updateInvoiceItem(int itemId,int saleItemId,int productId,const QString&description,int quantity,qlonglong unitPrice,int taxRate,qlonglong discount){
 qlonglong lineTotal=0;if(itemId<=0||description.trimmed().isEmpty()||taxRate<0||taxRate>10000||!calculateLineTotal(quantity,unitPrice,discount,lineTotal))return RepositoryResult<void>::failureResult("Invalid invoice item data.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery x(d);x.prepare("SELECT ii.invoice_id,i.status,i.sale_id FROM invoice_items ii JOIN invoices i ON i.id=ii.invoice_id WHERE ii.id=:id");x.bindValue(":id",itemId);if(!x.exec()||!x.next())return RepositoryResult<void>::failureResult("Invoice item was not found.");if(x.value(1).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<void>::failureResult("Finalized invoice items cannot be modified.");
 if(saleItemId!=0){QSqlQuery si(d);si.prepare("SELECT sale_id,product_id,unit_selling_price_minor FROM sale_items WHERE id=:id");si.bindValue(":id",saleItemId);if(!si.exec()||!si.next())return RepositoryResult<void>::failureResult("The referenced sale item does not exist.");if(si.value(0).toInt()!=x.value(2).toInt())return RepositoryResult<void>::failureResult("Invoice item does not match the invoice sale.");if(productId!=0&&si.value(1).toInt()!=productId)return RepositoryResult<void>::failureResult("Invoice item product does not match the sale item.");if(si.value(2).toLongLong()!=unitPrice)return RepositoryResult<void>::failureResult("Invoice item unit price does not match the sale item.");}
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start invoice item update transaction.");QSqlQuery q(d);q.prepare("UPDATE invoice_items SET sale_item_id=:saleitem,product_id=:product,product_description=:description,quantity=:quantity,unit_selling_price_minor=:unit,tax_rate_basis_points=:tax,discount_minor=:discount,line_total_minor=:line WHERE id=:id");q.bindValue(":saleitem",saleItemId==0?QVariant():QVariant(saleItemId));q.bindValue(":product",productId<=0?QVariant():QVariant(productId));q.bindValue(":description",description.trimmed());q.bindValue(":quantity",quantity);q.bindValue(":unit",unitPrice);q.bindValue(":tax",taxRate);q.bindValue(":discount",discount);q.bindValue(":line",lineTotal);q.bindValue(":id",itemId);if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to update invoice item: "+q.lastError().text()));if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Invoice item was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit invoice item update transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<void>InvoiceRepository::removeInvoiceItem(int itemId){
 if(itemId<=0)return RepositoryResult<void>::failureResult("Invoice item ID must be greater than zero.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
 QSqlQuery x(d);x.prepare("SELECT i.status FROM invoice_items ii JOIN invoices i ON i.id=ii.invoice_id WHERE ii.id=:id");x.bindValue(":id",itemId);
 if(!x.exec()||!x.next())return RepositoryResult<void>::failureResult("Invoice item was not found.");
 if(x.value(0).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<void>::failureResult("Finalized invoice items cannot be deleted.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start invoice item removal transaction.");
 QSqlQuery q(d);q.prepare("DELETE FROM invoice_items WHERE id=:id");q.bindValue(":id",itemId);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to remove invoice item: "+q.lastError().text()));
 if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Invoice item was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit invoice item removal transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<void>InvoiceRepository::deleteInvoice(int id){
 if(id<=0)return RepositoryResult<void>::failureResult("Invoice ID must be greater than zero.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
 QSqlQuery s(d);s.prepare("SELECT status FROM invoices WHERE id=:id");s.bindValue(":id",id);
 if(!s.exec()||!s.next())return RepositoryResult<void>::failureResult("Invoice was not found.");
 if(s.value(0).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<void>::failureResult("Finalized invoices cannot be deleted.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start invoice deletion transaction.");
 QSqlQuery q(d);q.prepare("DELETE FROM invoice_items WHERE invoice_id=:id");q.bindValue(":id",id);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to remove invoice items: "+q.lastError().text()));
 q.prepare("DELETE FROM invoices WHERE id=:id");q.bindValue(":id",id);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to delete invoice: "+q.lastError().text()));
 if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Invoice was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit invoice deletion transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<void>InvoiceRepository::recalc(QSqlDatabase&,int){return RepositoryResult<void>::successResult();}

} // namespace smartstock
