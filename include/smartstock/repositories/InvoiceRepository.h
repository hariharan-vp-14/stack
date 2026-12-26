#pragma once
#include "smartstock/models/Invoice.h"
#include "smartstock/models/InvoiceItem.h"
#include "smartstock/repositories/RepositoryResult.h"
#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>
namespace smartstock {
class InvoiceRepository {
public:
 explicit InvoiceRepository(QString connectionName=QStringLiteral("smartstock"));
 RepositoryResult<int> createInvoice(const QString&,int,const QString&,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&);
 RepositoryResult<Invoice> findById(int)const;
 RepositoryResult<std::vector<Invoice>> findAll()const;
 RepositoryResult<std::vector<Invoice>> findBySaleId(int)const;
 RepositoryResult<std::vector<Invoice>> findByCustomerId(int)const;
 RepositoryResult<std::vector<Invoice>> findByStatus(const QString&)const;
 RepositoryResult<std::vector<InvoiceItem>> findItemsByInvoiceId(int)const;
 RepositoryResult<void> updateInvoice(int,const QString&,int,const QString&,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&);
 RepositoryResult<int> addInvoiceItem(int,int,int,const QString&,int,qlonglong,int,qlonglong);
 RepositoryResult<void> updateInvoiceItem(int,int,int,const QString&,int,qlonglong,int,qlonglong);
 RepositoryResult<void> removeInvoiceItem(int);
 RepositoryResult<void> deleteInvoice(int);
private:
 bool validateStatus(const QString&,QString&)const;
 QString rollbackFailure(QSqlDatabase&,const QString&)const;
 RepositoryResult<void> recalc(QSqlDatabase&,int);
 Invoice invoiceFromQuery(const QSqlQuery&)const;
 InvoiceItem itemFromQuery(const QSqlQuery&)const;
 QString m_connectionName;
};
}
