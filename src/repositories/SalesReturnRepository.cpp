#include "smartstock/database/RepositorySavepoint.h"
#include "smartstock/repositories/SalesReturnRepository.h"
#include <QDateTime>
#include <QVariant>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <utility>

namespace smartstock {

SalesReturnRepository::SalesReturnRepository(QString connectionName)
    : m_connectionName(std::move(connectionName)) {}

bool SalesReturnRepository::validateStatus(const QString& status, QString& error) const
{
    const QString v=status.trimmed().toUpper();
    if(v!="DRAFT"&&v!="PENDING_ACCEPTANCE"&&v!="COMPLETED"&&v!="CANCELLED"&&v!="EXPIRED"){
        error="Sales return status must be DRAFT, PENDING_ACCEPTANCE, COMPLETED, CANCELLED, or EXPIRED."; return false;
    }
    return true;
}

QString SalesReturnRepository::rollbackFailure(QSqlDatabase& database, const QString& operationError) const
{
    QString error; if(!rollbackRepositorySavepoint(database,error)) return operationError+" Rollback failed: "+error;
    return operationError;
}

SalesReturn SalesReturnRepository::fromQuery(const QSqlQuery& q) const
{
    return SalesReturn(q.value(0).toInt(),q.value(1).toString(),q.value(2).toInt(),
        q.value(3).isNull()?0:q.value(3).toInt(),q.value(4).toInt(),q.value(5).toString(),
        q.value(6).isNull()?QString():q.value(6).toString(),q.value(7).toString(),
        q.value(8).toLongLong(),q.value(9).toLongLong(),q.value(10).toLongLong(),
        q.value(11).toLongLong(),q.value(12).isNull()?QString():q.value(12).toString(),
        q.value(13).isNull()?QString():q.value(13).toString(),q.value(14).toString(),q.value(15).toString());
}

SalesReturnItem SalesReturnRepository::itemFromQuery(const QSqlQuery& q) const
{
    return SalesReturnItem(q.value(0).toInt(),q.value(1).toInt(),q.value(2).toInt(),
        q.value(3).toInt(),q.value(4).toInt(),q.value(5).toLongLong(),q.value(6).toInt(),
        q.value(7).toLongLong(),q.value(8).toLongLong(),q.value(9).toString());
}

RepositoryResult<int> SalesReturnRepository::createSalesReturn(const QString& ref,int saleId,int createdBy,const QString& date,const QString& expires,const QString& status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong total,const QString& reason,const QString& notes)
{
    QString error;
    if(ref.trimmed().isEmpty()) return RepositoryResult<int>::failureResult("Sales return reference number is required.");
    if(saleId<=0||createdBy<=0) return RepositoryResult<int>::failureResult("Invalid sale or user ID.");
    if(date.trimmed().isEmpty()) return RepositoryResult<int>::failureResult("Sales return date is required.");
    if(!validateStatus(status,error)) return RepositoryResult<int>::failureResult(error);
    if(subtotal<0||tax<0||discount<0||total<0||discount>subtotal||total!=subtotal-discount+tax)
        return RepositoryResult<int>::failureResult("Invalid sales return totals.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
    if(!d.isValid()||!d.isOpen()) return RepositoryResult<int>::failureResult("Sales return repository database connection is not open.");
    QSqlQuery sale(d); sale.prepare("SELECT customer_id,status FROM sales WHERE id=:id");
    sale.bindValue(":id",saleId); if(!sale.exec()) return RepositoryResult<int>::failureResult("Failed to validate sale: "+sale.lastError().text());
    if(!sale.next()) return RepositoryResult<int>::failureResult("The referenced sale does not exist.");
    if(sale.value(1).toString()!=QStringLiteral("COMPLETED")) return RepositoryResult<int>::failureResult("Sales returns require a completed sale.");
    int customer=sale.value(0).isNull()?0:sale.value(0).toInt();
    QSqlQuery user(d); user.prepare("SELECT 1 FROM users WHERE id=:id AND is_active=1"); user.bindValue(":id",createdBy);
    if(!user.exec()||!user.next()) return RepositoryResult<int>::failureResult("The referenced user does not exist.");
    if(!beginRepositorySavepoint(d)) return RepositoryResult<int>::failureResult("Failed to start sales return transaction.");
    QSqlQuery q(d);
    q.prepare("INSERT INTO sales_returns(reference_number,sale_id,customer_id,created_by,return_date,expires_at,status,subtotal_minor,tax_minor,discount_minor,total_minor,reason,notes) "
              "VALUES(:ref,:sale,:customer,:user,:date,:expires,:status,:subtotal,:tax,:discount,:total,:reason,:notes)");
    q.bindValue(":ref",ref.trimmed()); q.bindValue(":sale",saleId);
    q.bindValue(":customer",customer==0?QVariant():QVariant(customer)); q.bindValue(":user",createdBy);
    q.bindValue(":date",date.trimmed()); q.bindValue(":expires",expires.trimmed().isEmpty()?QVariant():expires.trimmed());
    q.bindValue(":status",status.trimmed().toUpper()); q.bindValue(":subtotal",subtotal); q.bindValue(":tax",tax);
    q.bindValue(":discount",discount); q.bindValue(":total",total);
    q.bindValue(":reason",reason.trimmed().isEmpty()?QVariant():reason.trimmed()); q.bindValue(":notes",notes.trimmed().isEmpty()?QVariant():notes.trimmed());
    if(!q.exec()){QString x=q.lastError().text(); if(x.contains("UNIQUE",Qt::CaseInsensitive))x="A sales return with that reference number already exists."; return RepositoryResult<int>::failureResult(rollbackFailure(d,x));}
    if(!releaseRepositorySavepoint(d)) return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit sales return transaction."));
    return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<SalesReturn> SalesReturnRepository::findById(int id) const
{
    if(id<=0)return RepositoryResult<SalesReturn>::failureResult("Sales return ID must be greater than zero.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
    QSqlQuery q(d); q.prepare("SELECT id,reference_number,sale_id,customer_id,created_by,return_date,expires_at,status,subtotal_minor,tax_minor,discount_minor,total_minor,reason,notes,created_at,updated_at FROM sales_returns WHERE id=:id");
    q.bindValue(":id",id); if(!q.exec())return RepositoryResult<SalesReturn>::failureResult("Failed to retrieve sales return: "+q.lastError().text()); if(!q.next())return RepositoryResult<SalesReturn>::failureResult("Sales return was not found.");
    return RepositoryResult<SalesReturn>::successResult(fromQuery(q));
}

RepositoryResult<std::vector<SalesReturn>> SalesReturnRepository::findAll() const
{
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
    QSqlQuery q(d); if(!q.exec("SELECT id,reference_number,sale_id,customer_id,created_by,return_date,expires_at,status,subtotal_minor,tax_minor,discount_minor,total_minor,reason,notes,created_at,updated_at FROM sales_returns ORDER BY id"))
        return RepositoryResult<std::vector<SalesReturn>>::failureResult("Failed to retrieve sales returns: "+q.lastError().text());
    std::vector<SalesReturn> result; while(q.next())result.push_back(fromQuery(q));
    return RepositoryResult<std::vector<SalesReturn>>::successResult(std::move(result));
}

RepositoryResult<std::vector<SalesReturn>> SalesReturnRepository::findBySaleId(int saleId) const
{
    if(saleId<=0)return RepositoryResult<std::vector<SalesReturn>>::failureResult("Sale ID must be greater than zero.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false); QSqlQuery q(d);
    q.prepare("SELECT id,reference_number,sale_id,customer_id,created_by,return_date,expires_at,status,subtotal_minor,tax_minor,discount_minor,total_minor,reason,notes,created_at,updated_at FROM sales_returns WHERE sale_id=:id ORDER BY id");
    q.bindValue(":id",saleId); if(!q.exec())return RepositoryResult<std::vector<SalesReturn>>::failureResult("Failed to retrieve sales returns: "+q.lastError().text());
    std::vector<SalesReturn> result; while(q.next())result.push_back(fromQuery(q));
    return RepositoryResult<std::vector<SalesReturn>>::successResult(std::move(result));
}

RepositoryResult<std::vector<SalesReturnItem>> SalesReturnRepository::findItemsByReturnId(int id) const
{
    if(id<=0)return RepositoryResult<std::vector<SalesReturnItem>>::failureResult("Sales return ID must be greater than zero.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false); QSqlQuery q(d);
    q.prepare("SELECT id,sales_return_id,sale_item_id,product_id,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor,created_at FROM sales_return_items WHERE sales_return_id=:id ORDER BY id");
    q.bindValue(":id",id); if(!q.exec())return RepositoryResult<std::vector<SalesReturnItem>>::failureResult("Failed to retrieve sales return items: "+q.lastError().text());
    std::vector<SalesReturnItem> result; while(q.next())result.push_back(itemFromQuery(q));
    return RepositoryResult<std::vector<SalesReturnItem>>::successResult(std::move(result));
}

RepositoryResult<void> SalesReturnRepository::recalc(QSqlDatabase& d,int id,qlonglong tax,qlonglong discount)
{
    QSqlQuery s(d); s.prepare("SELECT COALESCE(SUM(line_total_minor),0) FROM sales_return_items WHERE sales_return_id=:id"); s.bindValue(":id",id);
    if(!s.exec()||!s.next()) return RepositoryResult<void>::failureResult("Failed to recalculate sales return totals.");
    qlonglong subtotal=s.value(0).toLongLong(); if(discount>subtotal)return RepositoryResult<void>::failureResult("Sales return discount cannot exceed subtotal.");
    qlonglong total=subtotal-discount+tax;
    QSqlQuery u(d); u.prepare("UPDATE sales_returns SET subtotal_minor=:subtotal,tax_minor=:tax,discount_minor=:discount,total_minor=:total,updated_at=:updated WHERE id=:id");
    u.bindValue(":subtotal",subtotal); u.bindValue(":tax",tax); u.bindValue(":discount",discount); u.bindValue(":total",total);
    u.bindValue(":updated",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)); u.bindValue(":id",id);
    if(!u.exec()) return RepositoryResult<void>::failureResult("Failed to update sales return totals: "+u.lastError().text());
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SalesReturnRepository::updateSalesReturn(int id,const QString& ref,int customerId,const QString& date,const QString& expires,const QString& status,qlonglong subtotal,qlonglong tax,qlonglong discount,qlonglong total,const QString& reason,const QString& notes)
{
    QString error;if(id<=0)return RepositoryResult<void>::failureResult("Sales return ID must be greater than zero.");
    if(ref.trimmed().isEmpty()||date.trimmed().isEmpty()||!validateStatus(status,error)||subtotal<0||tax<0||discount<0||total<0||discount>subtotal||total!=subtotal-discount+tax)
        return RepositoryResult<void>::failureResult(error.isEmpty()?QStringLiteral("Invalid sales return data."):error);
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);if(!d.isValid()||!d.isOpen())return RepositoryResult<void>::failureResult("Sales return database connection is not open.");
    QSqlQuery returnQuery(d);
    returnQuery.prepare("SELECT sale_id FROM sales_returns WHERE id=:id");
    returnQuery.bindValue(":id",id);
    if(!returnQuery.exec()||!returnQuery.next())
        return RepositoryResult<void>::failureResult("Sales return was not found.");
    const int saleId=returnQuery.value(0).toInt();
    if(customerId!=0){
        QSqlQuery saleQuery(d);
        saleQuery.prepare("SELECT customer_id FROM sales WHERE id=:id");
        saleQuery.bindValue(":id",saleId);
        if(!saleQuery.exec()||!saleQuery.next())
            return RepositoryResult<void>::failureResult("The referenced sale does not exist.");
        if(saleQuery.value(0).isNull() ||
           saleQuery.value(0).toInt()!=customerId){
            return RepositoryResult<void>::failureResult(
                "Sales return customer does not match the original sale.");
        }
    }
    if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start sales return update transaction.");
    QSqlQuery q(d);q.prepare("UPDATE sales_returns SET reference_number=:ref,customer_id=:customer,return_date=:date,expires_at=:expires,status=:status,subtotal_minor=:subtotal,tax_minor=:tax,discount_minor=:discount,total_minor=:total,reason=:reason,notes=:notes,updated_at=:updated WHERE id=:id");
    q.bindValue(":ref",ref.trimmed());q.bindValue(":customer",customerId<=0?QVariant():QVariant(customerId));q.bindValue(":date",date.trimmed());q.bindValue(":expires",expires.trimmed().isEmpty()?QVariant():expires.trimmed());q.bindValue(":status",status.trimmed().toUpper());q.bindValue(":subtotal",subtotal);q.bindValue(":tax",tax);q.bindValue(":discount",discount);q.bindValue(":total",total);q.bindValue(":reason",reason.trimmed().isEmpty()?QVariant():reason.trimmed());q.bindValue(":notes",notes.trimmed().isEmpty()?QVariant():notes.trimmed());q.bindValue(":updated",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));q.bindValue(":id",id);
    if(!q.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to update sales return: "+q.lastError().text()));
    if(q.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Sales return was not found."));
    if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit sales return update transaction."));
    return RepositoryResult<void>::successResult();
}

RepositoryResult<int> SalesReturnRepository::addSalesReturnItem(int returnId,int saleItemId,int quantity,qlonglong unitSellingPriceMinor,int taxRate,qlonglong discount)
{
    if(returnId<=0||saleItemId<=0||quantity<=0||unitSellingPriceMinor<0||taxRate<0||taxRate>10000||discount<0||discount>quantity*unitSellingPriceMinor)return RepositoryResult<int>::failureResult("Invalid sales return item data.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
    QSqlQuery si(d);si.prepare("SELECT product_id,unit_selling_price_minor,sale_id FROM sale_items WHERE id=:id");si.bindValue(":id",saleItemId);if(!si.exec()||!si.next())return RepositoryResult<int>::failureResult("The referenced sale item does not exist.");if(si.value(1).toLongLong()!=unitSellingPriceMinor)return RepositoryResult<int>::failureResult("Sales return unit price does not match the original sale item.");
    QSqlQuery sr(d);sr.prepare("SELECT status,tax_minor,discount_minor,sale_id FROM sales_returns WHERE id=:id");sr.bindValue(":id",returnId);if(!sr.exec()||!sr.next())return RepositoryResult<int>::failureResult("Sales return was not found.");if(sr.value(0).toString()!="DRAFT")return RepositoryResult<int>::failureResult("Sales return items require a DRAFT return.");if(sr.value(3).toInt()!=si.value(2).toInt())return RepositoryResult<int>::failureResult("Sales return does not match the original sale.");
    qlonglong tax=sr.value(1).toLongLong(),headerDiscount=sr.value(2).toLongLong(),line=quantity*unitSellingPriceMinor-discount;
    if(!beginRepositorySavepoint(d))return RepositoryResult<int>::failureResult("Failed to start sales return item transaction.");
    QSqlQuery q(d);q.prepare("INSERT INTO sales_return_items(sales_return_id,sale_item_id,product_id,quantity,unit_selling_price_minor,tax_rate_basis_points,discount_minor,line_total_minor) VALUES(:return,:saleitem,:product,:quantity,:unit,:tax,:discount,:line)");
    q.bindValue(":return",returnId);q.bindValue(":saleitem",saleItemId);q.bindValue(":product",si.value(0).toInt());q.bindValue(":quantity",quantity);q.bindValue(":unit",unitSellingPriceMinor);q.bindValue(":tax",taxRate);q.bindValue(":discount",discount);q.bindValue(":line",line);
    if(!q.exec())return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to add sales return item: "+q.lastError().text()));
    RepositoryResult<void> r=recalc(d,returnId,tax,headerDiscount);if(!r.success)return RepositoryResult<int>::failureResult(rollbackFailure(d,r.error));if(!releaseRepositorySavepoint(d))return RepositoryResult<int>::failureResult(rollbackFailure(d,"Failed to commit sales return item transaction."));
    return RepositoryResult<int>::successResult(q.lastInsertId().toInt());
}

RepositoryResult<void> SalesReturnRepository::updateSalesReturnItem(int itemId,int saleItemId,int quantity,qlonglong unitSellingPriceMinor,int taxRate,qlonglong discount)
{
    if(itemId<=0||saleItemId<=0||quantity<=0||unitSellingPriceMinor<0||taxRate<0||taxRate>10000||discount<0||discount>quantity*unitSellingPriceMinor)return RepositoryResult<void>::failureResult("Invalid sales return item data.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);
    QSqlQuery si(d);si.prepare("SELECT product_id,unit_selling_price_minor,sale_id FROM sale_items WHERE id=:id");si.bindValue(":id",saleItemId);if(!si.exec()||!si.next())return RepositoryResult<void>::failureResult("The referenced sale item does not exist.");if(si.value(1).toLongLong()!=unitSellingPriceMinor)return RepositoryResult<void>::failureResult("Sales return unit price does not match the original sale item.");
    QSqlQuery x(d);x.prepare("SELECT sri.sales_return_id,sr.status,sr.tax_minor,sr.discount_minor,sr.sale_id FROM sales_return_items sri JOIN sales_returns sr ON sr.id=sri.sales_return_id WHERE sri.id=:id");x.bindValue(":id",itemId);if(!x.exec()||!x.next())return RepositoryResult<void>::failureResult("Sales return item was not found.");if(x.value(1).toString()!="DRAFT")return RepositoryResult<void>::failureResult("Sales return items can only be changed in DRAFT.");
    if(si.value(2).toInt()!=x.value(4).toInt())return RepositoryResult<void>::failureResult("Sales return item does not match the original sale.");
    int returnId=x.value(0).toInt();qlonglong tax=x.value(2).toLongLong(),headerDiscount=x.value(3).toLongLong();
    if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start sales return item update transaction.");
    QSqlQuery u(d);u.prepare("UPDATE sales_return_items SET sale_item_id=:saleitem,product_id=:product,quantity=:quantity,unit_selling_price_minor=:unit,tax_rate_basis_points=:tax,discount_minor=:discount,line_total_minor=:line WHERE id=:id");u.bindValue(":saleitem",saleItemId);u.bindValue(":product",si.value(0).toInt());u.bindValue(":quantity",quantity);u.bindValue(":unit",unitSellingPriceMinor);u.bindValue(":tax",taxRate);u.bindValue(":discount",discount);u.bindValue(":line",quantity*unitSellingPriceMinor-discount);u.bindValue(":id",itemId);
    if(!u.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to update sales return item: "+u.lastError().text()));
    if(u.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Sales return item was not found."));
    RepositoryResult<void> r=recalc(d,returnId,tax,headerDiscount);if(!r.success)return RepositoryResult<void>::failureResult(rollbackFailure(d,r.error));if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit sales return item update transaction."));
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SalesReturnRepository::removeSalesReturnItem(int itemId)
{
    if(itemId<=0)return RepositoryResult<void>::failureResult("Sales return item ID must be greater than zero.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery x(d);x.prepare("SELECT sri.sales_return_id,sr.status,sr.tax_minor,sr.discount_minor FROM sales_return_items sri JOIN sales_returns sr ON sr.id=sri.sales_return_id WHERE sri.id=:id");x.bindValue(":id",itemId);if(!x.exec()||!x.next())return RepositoryResult<void>::failureResult("Sales return item was not found.");if(x.value(1).toString()!="DRAFT")return RepositoryResult<void>::failureResult("Sales return items can only be removed in DRAFT.");int returnId=x.value(0).toInt();qlonglong tax=x.value(2).toLongLong(),headerDiscount=x.value(3).toLongLong();
    if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start sales return item removal transaction.");
    QSqlQuery u(d);u.prepare("DELETE FROM sales_return_items WHERE id=:id");u.bindValue(":id",itemId);
    if(!u.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to remove sales return item: "+u.lastError().text()));
    if(u.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Sales return item was not found."));
    RepositoryResult<void> r=recalc(d,returnId,tax,headerDiscount);if(!r.success)return RepositoryResult<void>::failureResult(rollbackFailure(d,r.error));if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit sales return item removal transaction."));
    return RepositoryResult<void>::successResult();
}

RepositoryResult<void> SalesReturnRepository::deleteSalesReturn(int id)
{
    if(id<=0)return RepositoryResult<void>::failureResult("Sales return ID must be greater than zero.");
    QSqlDatabase d=QSqlDatabase::database(m_connectionName,false);QSqlQuery s(d);s.prepare("SELECT status FROM sales_returns WHERE id=:id");s.bindValue(":id",id);if(!s.exec()||!s.next())return RepositoryResult<void>::failureResult("Sales return was not found.");if(s.value(0).toString()!="DRAFT")return RepositoryResult<void>::failureResult("Only DRAFT sales returns can be deleted.");
    if(!beginRepositorySavepoint(d))return RepositoryResult<void>::failureResult("Failed to start sales return deletion transaction.");
    QSqlQuery u(d);u.prepare("DELETE FROM sales_returns WHERE id=:id");u.bindValue(":id",id);
    if(!u.exec())return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to delete sales return: "+u.lastError().text()));
    if(u.numRowsAffected()!=1)return RepositoryResult<void>::failureResult(rollbackFailure(d,"Sales return was not found."));
    if(!releaseRepositorySavepoint(d))return RepositoryResult<void>::failureResult(rollbackFailure(d,"Failed to commit sales return deletion transaction."));
    return RepositoryResult<void>::successResult();
}

} // namespace smartstock
