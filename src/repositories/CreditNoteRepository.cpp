#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/CreditNoteRepository.h"
#include "smartstock/services/AuthorizationService.h"
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <limits>
#include <utility>

namespace smartstock {
namespace {
bool validCreditNoteTotals(
    qlonglong subtotal,
    qlonglong tax,
    qlonglong discount,
    qlonglong amount)
{
    constexpr qlonglong max = std::numeric_limits<qlonglong>::max();
    if (subtotal < 0 || tax < 0 || discount < 0 || amount < 0 ||
        discount > subtotal) {
        return false;
    }
    const qlonglong net = subtotal - discount;
    return tax <= max - net && amount == net + tax;
}

bool calculateCreditLineTotal(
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

CreditNoteRepository::CreditNoteRepository(QString c):m_connectionName(std::move(c)){}
CreditNoteRepository::CreditNoteRepository(
    AuthorizationService& authorization,
    QString c)
    : m_connectionName(std::move(c)),
      m_authorization(&authorization)
{
}
RepositoryResult<void> CreditNoteRepository::authorizeLifecycleMutation() const
{
 if (m_authorization == nullptr) {
  return RepositoryResult<void>::failureResult(
      "Credit-note lifecycle authorization is required.");
 }
 return m_authorization->requireAdministrator();
}
bool CreditNoteRepository::validateStatus(const QString&s,QString&e)const{const QString v=s.trimmed().toUpper();if(v!="DRAFT"&&v!="ISSUED"&&v!="VOIDED"){e="Credit note status must be DRAFT, ISSUED, or VOIDED.";return false;}return true;}
QString CreditNoteRepository::rollbackFailure(QSqlDatabase&d,const QString&e)const{QString error;if(!rollbackRepositorySavepoint(d,error))return e+" Rollback failed: "+error;return e;}
CreditNote CreditNoteRepository::creditNoteFromQuery(const QSqlQuery&q)const{return CreditNote(q.value(0).toInt(),q.value(1).toString(),q.value(2).toInt(),q.value(3).isNull()?0:q.value(3).toInt(),q.value(4).isNull()?0:q.value(4).toInt(),q.value(5).isNull()?0:q.value(5).toInt(),q.value(6).toString(),q.value(7).toString(),q.value(8).toLongLong(),q.value(9).toLongLong(),q.value(10).toLongLong(),q.value(11).toLongLong(),q.value(12).toString(),q.value(13).isNull()?QString():q.value(13).toString(),q.value(14).toInt(),q.value(15).toString());}
CreditNoteItem CreditNoteRepository::itemFromQuery(const QSqlQuery&q)const{return CreditNoteItem(q.value(0).toInt(),q.value(1).toInt(),q.value(2).isNull()?0:q.value(2).toInt(),q.value(3).isNull()?0:q.value(3).toInt(),q.value(4).toString(),q.value(5).toInt(),q.value(6).toLongLong(),q.value(7).toInt(),q.value(8).toLongLong(),q.value(9).toLongLong(),q.value(10).toString());}

RepositoryResult<int>CreditNoteRepository::createCreditNote(const QString&number,int invoiceId,int customerId,int saleReturnId,int refundId,const QString&issueDate,const QString&status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong amount,const QString&reason,const QString&notes,int createdBy){
 QString e;if(number.trimmed().isEmpty())return RepositoryResult<int>::failureResult("Credit note number is required.");if(invoiceId<=0||createdBy<=0)return RepositoryResult<int>::failureResult("Invalid invoice or user ID.");if(issueDate.trimmed().isEmpty()||reason.trimmed().isEmpty())return RepositoryResult<int>::failureResult("Issue date and reason are required.");if(!validateStatus(status,e))return RepositoryResult<int>::failureResult(e);if(status.trimmed().toUpper()!=QStringLiteral("DRAFT"))return RepositoryResult<int>::failureResult("Credit notes must be created as DRAFT.");if(!validCreditNoteTotals(subtotal,tax,discount,amount))return RepositoryResult<int>::failureResult("Invalid credit note totals.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);if(!d.isValid()||!d.isOpen())return RepositoryResult<int>::failureResult("Credit note repository database connection is not open.");
 QSqlQuery inv(d);inv.prepare("SELECT customer_id,total_minor FROM invoices WHERE id=:id");inv.bindValue(":id",invoiceId);if(!inv.exec()||!inv.next())return RepositoryResult<int>::failureResult("The referenced invoice does not exist.");
 if(customerId!=0&&(inv.value(0).isNull()||inv.value(0).toInt()!=customerId))return RepositoryResult<int>::failureResult("Credit note customer does not match the invoice.");
 QSqlQuery user(d);user.prepare("SELECT 1 FROM users WHERE id=:id AND is_active=1");user.bindValue(":id",createdBy);if(!user.exec()||!user.next())return RepositoryResult<int>::failureResult("The referenced user is not active.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<int>::failureResult("Failed to start credit note transaction.");
 QSqlQuery q(d);q.prepare("INSERT INTO credit_notes(credit_note_number,invoice_id,customer_id,sale_return_id,refund_id,issue_date,status,subtotal_minor,tax_minor,discount_minor,amount_minor,reason,notes,created_by) VALUES(:number,:invoice,:customer,:sale_return,:refund,:issue,:status,:subtotal,:tax,:discount,:amount,:reason,:notes,:created_by)");
 q.bindValue(":number",number.trimmed());q.bindValue(":invoice",invoiceId);q.bindValue(":customer",customerId<=0?QVariant():QVariant(customerId));q.bindValue(":sale_return",saleReturnId<=0?QVariant():QVariant(saleReturnId));q.bindValue(":refund",refundId<=0?QVariant():QVariant(refundId));q.bindValue(":issue",issueDate.trimmed());q.bindValue(":status",status.trimmed().toUpper());q.bindValue(":subtotal",subtotal);q.bindValue(":tax",tax);q.bindValue(":discount",discount);q.bindValue(":amount",amount);q.bindValue(":reason",reason.trimmed());q.bindValue(":notes",notes.trimmed().isEmpty()?QVariant():notes.trimmed());q.bindValue(":created_by",createdBy);
 if(!q.exec()){QString x=q.lastError().text();if(x.contains("UNIQUE",Qt::CaseInsensitive))x="A credit note with that number already exists.";return RepositoryResult<int>::failureResult(rollbackFailure(d,x));}if(!releaseRepositorySavepoint(d))return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit credit note transaction."));
 return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<CreditNote>CreditNoteRepository::findById(int id)const{if(id<=0)return RepositoryResult<CreditNote>::failureResult("Credit note ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,credit_note_number,invoice_id,customer_id,sale_return_id,refund_id,issue_date,status,subtotal_minor,tax_minor,discount_minor,amount_minor,reason,notes,created_by,created_at FROM credit_notes WHERE id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<CreditNote>::failureResult("Failed: "+q.lastError().text());if(!q.next())return RepositoryResult<CreditNote>::failureResult("Credit note was not found.");return RepositoryResult<CreditNote>::successResult(creditNoteFromQuery(q));}
RepositoryResult<std::vector<CreditNote>>CreditNoteRepository::findAll()const{QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);if(!q.exec("SELECT id,credit_note_number,invoice_id,customer_id,sale_return_id,refund_id,issue_date,status,subtotal_minor,tax_minor,discount_minor,amount_minor,reason,notes,created_by,created_at FROM credit_notes ORDER BY id"))return RepositoryResult<std::vector<CreditNote>>::failureResult("Failed: "+q.lastError().text());std::vector<CreditNote>v;while(q.next())v.push_back(creditNoteFromQuery(q));return RepositoryResult<std::vector<CreditNote>>::successResult(std::move(v));}
RepositoryResult<std::vector<CreditNote>>CreditNoteRepository::findByInvoiceId(int id)const{if(id<=0)return RepositoryResult<std::vector<CreditNote>>::failureResult("Invoice ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,credit_note_number,invoice_id,customer_id,sale_return_id,refund_id,issue_date,status,subtotal_minor,tax_minor,discount_minor,amount_minor,reason,notes,created_by,created_at FROM credit_notes WHERE invoice_id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<std::vector<CreditNote>>::failureResult("Failed: "+q.lastError().text());std::vector<CreditNote>v;while(q.next())v.push_back(creditNoteFromQuery(q));return RepositoryResult<std::vector<CreditNote>>::successResult(std::move(v));}
RepositoryResult<std::vector<CreditNote>>CreditNoteRepository::findByStatus(const QString&status)const{QString e;if(!validateStatus(status,e))return RepositoryResult<std::vector<CreditNote>>::failureResult(e);QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,credit_note_number,invoice_id,customer_id,sale_return_id,refund_id,issue_date,status,subtotal_minor,tax_minor,discount_minor,amount_minor,reason,notes,created_by,created_at FROM credit_notes WHERE status=:status");q.bindValue(":status",status.trimmed().toUpper());if(!q.exec())return RepositoryResult<std::vector<CreditNote>>::failureResult("Failed: "+q.lastError().text());std::vector<CreditNote>v;while(q.next())v.push_back(creditNoteFromQuery(q));return RepositoryResult<std::vector<CreditNote>>::successResult(std::move(v));}
RepositoryResult<std::vector<CreditNoteItem>>CreditNoteRepository::findItemsByCreditNoteId(int id)const{if(id<=0)return RepositoryResult<std::vector<CreditNoteItem>>::failureResult("Credit note ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("SELECT id,credit_note_id,invoice_item_id,product_id,product_description,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor,created_at FROM credit_note_items WHERE credit_note_id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<std::vector<CreditNoteItem>>::failureResult("Failed: "+q.lastError().text());std::vector<CreditNoteItem>v;while(q.next())v.push_back(itemFromQuery(q));return RepositoryResult<std::vector<CreditNoteItem>>::successResult(std::move(v));}

RepositoryResult<void>CreditNoteRepository::issueCreditNote(int id){
 const auto authorization = authorizeLifecycleMutation();
 if (!authorization.success) return authorization;
 if(id<=0)return RepositoryResult<void>::failureResult("Credit note ID must be greater than zero.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
 if(!d.isValid()||!d.isOpen())return RepositoryResult<void>::failureResult("Credit note database connection is not open.");
 QSqlQuery current(d);current.prepare("SELECT status FROM credit_notes WHERE id=:id");current.bindValue(":id",id);
 if(!current.exec()||!current.next())return RepositoryResult<void>::failureResult("Credit note was not found.");
 if(current.value(0).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<void>::failureResult("Only DRAFT credit notes may be issued.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start credit note issue transaction.");
 QSqlQuery q(d);q.prepare("UPDATE credit_notes SET status='ISSUED' WHERE id=:id");q.bindValue(":id",id);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to issue credit note: "+q.lastError().text()));
 if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Credit note was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit credit note issue transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<void>CreditNoteRepository::updateCreditNote(int id,const QString&number,int invoiceId,int customerId,int saleReturnId,int refundId,const QString&issueDate,const QString&status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong amount,const QString&reason,const QString&notes){
 const auto authorization = authorizeLifecycleMutation();
 if (!authorization.success) return authorization;
 if(id<=0)return RepositoryResult<void>::failureResult("Credit note ID must be greater than zero.");QString e;if(!validateStatus(status,e))return RepositoryResult<void>::failureResult(e);
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);if(!d.isValid()||!d.isOpen())return RepositoryResult<void>::failureResult("Credit note database connection is not open.");
 QSqlQuery old(d);old.prepare("SELECT credit_note_number,invoice_id,status,amount_minor FROM credit_notes WHERE id=:id");old.bindValue(":id",id);if(!old.exec()||!old.next())return RepositoryResult<void>::failureResult("Credit note was not found.");
 if(old.value(2).toString()!=QStringLiteral("ISSUED")||status.trimmed().toUpper()!=QStringLiteral("VOIDED"))return RepositoryResult<void>::failureResult("Only ISSUED credit notes may transition to VOIDED.");
 if(old.value(0).toString()!=number.trimmed()||old.value(1).toInt()!=invoiceId||old.value(3).toLongLong()!=amount)return RepositoryResult<void>::failureResult("Credit note number, invoice, and amount cannot change.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start credit note update transaction.");
 QSqlQuery q(d);q.prepare("UPDATE credit_notes SET status=:status WHERE id=:id");q.bindValue(":status",QStringLiteral("VOIDED"));q.bindValue(":id",id);
 if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to void credit note: "+q.lastError().text()));
 if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Credit note was not found."));
 if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit credit note update transaction."));
 return RepositoryResult<void>::successResult();
}

RepositoryResult<int>CreditNoteRepository::addCreditNoteItem(int creditNoteId,int invoiceItemId,int productId,const QString&description,int quantity,qlonglong unitPrice,int taxRate,qlonglong discount){
 qlonglong lineTotal=0;if(creditNoteId<=0||invoiceItemId<=0||description.trimmed().isEmpty()||taxRate<0||taxRate>10000||!calculateCreditLineTotal(quantity,unitPrice,discount,lineTotal))return RepositoryResult<int>::failureResult("Invalid credit note item data.");
 QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery cn(d);cn.prepare("SELECT invoice_id,status FROM credit_notes WHERE id=:id");cn.bindValue(":id",creditNoteId);if(!cn.exec()||!cn.next())return RepositoryResult<int>::failureResult("Credit note was not found.");if(cn.value(1).toString()!=QStringLiteral("DRAFT"))return RepositoryResult<int>::failureResult("Credit note items may only be added to a draft.");
 QSqlQuery ii(d);ii.prepare("SELECT invoice_id,product_id,unit_selling_price_minor FROM invoice_items WHERE id=:id");ii.bindValue(":id",invoiceItemId);if(!ii.exec()||!ii.next())return RepositoryResult<int>::failureResult("The referenced invoice item does not exist.");if(ii.value(0).toInt()!=cn.value(0).toInt())return RepositoryResult<int>::failureResult("Credit note item does not match the credit note invoice.");if(productId!=0&&ii.value(1).isNull()==false&&ii.value(1).toInt()!=productId)return RepositoryResult<int>::failureResult("Credit note item product does not match the invoice item.");if(ii.value(2).toLongLong()!=unitPrice)return RepositoryResult<int>::failureResult("Credit note item unit price does not match the invoice item.");
 QSqlQuery cumulative(d);
 cumulative.prepare("SELECT COALESCE(SUM(cni.quantity),0), "
                   "(SELECT quantity FROM invoice_items WHERE id=:invoice_item_id) "
                   "FROM credit_note_items cni "
                   "JOIN credit_notes cn ON cn.id=cni.credit_note_id "
                   "WHERE cni.invoice_item_id=:invoice_item_id "
                   "AND (cn.status='ISSUED' OR cn.id=:credit_note_id)");
 cumulative.bindValue(":invoice_item_id",invoiceItemId);
 cumulative.bindValue(":credit_note_id",creditNoteId);
 if(!cumulative.exec()||!cumulative.next())return RepositoryResult<int>::failureResult("Unable to verify credited quantity.");
 bool activeOk=false,originalOk=false;
 const qlonglong activeCredited=cumulative.value(0).toLongLong(&activeOk);
 const qlonglong originalQuantity=cumulative.value(1).toLongLong(&originalOk);
 if(!activeOk||!originalOk||originalQuantity<=0||originalQuantity>std::numeric_limits<int>::max()||
    activeCredited<0||activeCredited>originalQuantity||
    quantity>originalQuantity-activeCredited)return RepositoryResult<int>::failureResult("Credit quantity exceeds the remaining creditable quantity.");
 if(!beginRepositorySavepoint(d))return RepositoryResult<int>::failureResult("Failed to start credit note item transaction.");
 QSqlQuery q(d);q.prepare("INSERT INTO credit_note_items(credit_note_id,invoice_item_id,product_id,product_description,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor) VALUES(:credit,:invoiceitem,:product,:description,:quantity,:unit,:tax,:discount,:line)");
 q.bindValue(":credit",creditNoteId);q.bindValue(":invoiceitem",invoiceItemId);q.bindValue(":product",productId<=0?QVariant():QVariant(productId));q.bindValue(":description",description.trimmed());q.bindValue(":quantity",quantity);q.bindValue(":unit",unitPrice);q.bindValue(":tax",taxRate);q.bindValue(":discount",discount);q.bindValue(":line",lineTotal);
 if(!q.exec())return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to add credit note item: "+q.lastError().text()));if(!releaseRepositorySavepoint(d))return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit credit note item transaction."));
 return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<void>CreditNoteRepository::updateCreditNoteItem(int,int,int,const QString&,int,qlonglong,int,qlonglong){return RepositoryResult<void>::failureResult("Credit note items cannot be modified.");}
RepositoryResult<void>CreditNoteRepository::removeCreditNoteItem(int){return RepositoryResult<void>::failureResult("Credit note items cannot be deleted.");}
RepositoryResult<void>CreditNoteRepository::deleteCreditNote(int id){const auto authorization=authorizeLifecycleMutation();if(!authorization.success)return authorization;if(id<=0)return RepositoryResult<void>::failureResult("Credit note ID must be greater than zero.");QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery q(d);q.prepare("DELETE FROM credit_notes WHERE id=:id");q.bindValue(":id",id);if(!q.exec())return RepositoryResult<void>::failureResult("Failed to delete credit note: "+q.lastError().text());if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult("Credit note was not found.");return RepositoryResult<void>::successResult();}

RepositoryResult<void>CreditNoteRepository::recalc(QSqlDatabase&,int){return RepositoryResult<void>::successResult();}

} // namespace smartstock
