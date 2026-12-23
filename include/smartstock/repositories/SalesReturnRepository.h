#pragma once
#include "smartstock/models/SalesReturn.h"
#include "smartstock/models/SalesReturnItem.h"
#include "smartstock/repositories/RepositoryResult.h"
#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>
namespace smartstock {
class SalesReturnRepository {
public:
 explicit SalesReturnRepository(QString connectionName=QStringLiteral("smartstock"));
 RepositoryResult<int> createSalesReturn(const QString&,int,int,const QString&,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&);
 RepositoryResult<SalesReturn> findById(int)const;
 RepositoryResult<std::vector<SalesReturn>> findAll()const;
 RepositoryResult<std::vector<SalesReturn>> findBySaleId(int)const;
 RepositoryResult<std::vector<SalesReturnItem>> findItemsByReturnId(int)const;
 RepositoryResult<void> updateSalesReturn(int,const QString&,int,const QString&,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&);
 RepositoryResult<int> addSalesReturnItem(int,int,int,qlonglong,int,qlonglong);
 RepositoryResult<void> updateSalesReturnItem(int,int,int,qlonglong,int,qlonglong);
 RepositoryResult<void> removeSalesReturnItem(int);
 RepositoryResult<void> deleteSalesReturn(int);
private:
 bool validateStatus(const QString&,QString&)const;
 QString rollbackFailure(QSqlDatabase&,const QString&)const;
 RepositoryResult<void> recalc(QSqlDatabase&,int,qlonglong,qlonglong);
 SalesReturn fromQuery(const QSqlQuery&)const;
 SalesReturnItem itemFromQuery(const QSqlQuery&)const;
 QString m_connectionName;
};
}
