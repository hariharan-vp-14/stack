#pragma once
#include "smartstock/models/CreditNote.h"
#include "smartstock/models/CreditNoteItem.h"
#include "smartstock/repositories/RepositoryResult.h"
#include <QString>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <vector>
namespace smartstock {
class AuthorizationService;

class CreditNoteRepository {
public:
 explicit CreditNoteRepository(QString connectionName=QStringLiteral("smartstock"));
 CreditNoteRepository(AuthorizationService& authorization,
     QString connectionName=QStringLiteral("smartstock"));
 RepositoryResult<int> createCreditNote(const QString&,int,int,int,int,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&,int);
 RepositoryResult<CreditNote> findById(int)const;
 RepositoryResult<std::vector<CreditNote>> findAll()const;
 RepositoryResult<std::vector<CreditNote>> findByInvoiceId(int)const;
 RepositoryResult<std::vector<CreditNote>> findByStatus(const QString&)const;
 RepositoryResult<std::vector<CreditNoteItem>> findItemsByCreditNoteId(int)const;
 RepositoryResult<void> issueCreditNote(int);
 RepositoryResult<void> updateCreditNote(int,const QString&,int,int,int,int,const QString&,const QString&,qlonglong,qlonglong,qlonglong,qlonglong,const QString&,const QString&);
 RepositoryResult<int> addCreditNoteItem(int,int,int,const QString&,int,qlonglong,int,qlonglong);
 RepositoryResult<void> updateCreditNoteItem(int,int,int,const QString&,int,qlonglong,int,qlonglong);
 RepositoryResult<void> removeCreditNoteItem(int);
 RepositoryResult<void> deleteCreditNote(int);
private:
 RepositoryResult<void> authorizeLifecycleMutation() const;
 bool validateStatus(const QString&,QString&)const;
 QString rollbackFailure(QSqlDatabase&,const QString&)const;
 RepositoryResult<void> recalc(QSqlDatabase&,int);
 CreditNote creditNoteFromQuery(const QSqlQuery&)const;
 CreditNoteItem itemFromQuery(const QSqlQuery&)const;
 QString m_connectionName;
 AuthorizationService* m_authorization = nullptr;
};
}
