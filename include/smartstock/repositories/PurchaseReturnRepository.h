#pragma once
#include "smartstock/models/PurchaseReturn.h"
#include "smartstock/models/PurchaseReturnItem.h"
#include "smartstock/repositories/RepositoryResult.h"
#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>
namespace smartstock {
class PurchaseReturnRepository {
public:
 explicit PurchaseReturnRepository(QString connectionName=QStringLiteral("smartstock"));
 RepositoryResult<int> createPurchaseReturn(const QString&,int,int,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&);
 RepositoryResult<PurchaseReturn> findById(int)const;
 RepositoryResult<std::vector<PurchaseReturn>> findAll()const;
 RepositoryResult<std::vector<PurchaseReturn>> findByPurchaseId(int)const;
 RepositoryResult<std::vector<PurchaseReturnItem>> findItemsByReturnId(int)const;
 RepositoryResult<void> updatePurchaseReturn(int,const QString&,int,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&);
 RepositoryResult<int> addPurchaseReturnItem(int,int,int,qlonglong,int,qlonglong);
 RepositoryResult<void> updatePurchaseReturnItem(int,int,int,qlonglong,int,qlonglong);
 RepositoryResult<void> removePurchaseReturnItem(int);
 RepositoryResult<void> deletePurchaseReturn(int);
private:
 bool validateStatus(const QString&,QString&)const;
 QString rollbackFailure(QSqlDatabase&,const QString&)const;
 RepositoryResult<void> recalc(QSqlDatabase&,int,qlonglong,qlonglong);
 PurchaseReturn fromQuery(const QSqlQuery&)const;
 PurchaseReturnItem itemFromQuery(const QSqlQuery&)const;
 QString m_connectionName;
};
}
