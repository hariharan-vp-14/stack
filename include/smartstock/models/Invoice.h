#pragma once
#include <QString>
namespace smartstock {
class Invoice {
public:
 Invoice()=default;
 Invoice(int id,QString invoiceNumber,int saleId,int customerId,QString issueDate,QString dueDate,QString status,qlonglong subtotalMinor,qlonglong taxMinor,qlonglong discountMinor,qlonglong totalMinor,QString notes,QString createdAt,QString updatedAt);
 int id()const; const QString&invoiceNumber()const; int saleId()const; int customerId()const;
 const QString&issueDate()const; const QString&dueDate()const; const QString&status()const;
 qlonglong subtotalMinor()const; qlonglong taxMinor()const; qlonglong discountMinor()const; qlonglong totalMinor()const;
 const QString&notes()const; const QString&createdAt()const; const QString&updatedAt()const;
private:
 int m_id=0,m_saleId=0,m_customerId=0; QString m_invoiceNumber,m_issueDate,m_dueDate,m_status,m_notes,m_createdAt,m_updatedAt;
 qlonglong m_subtotalMinor=0,m_taxMinor=0,m_discountMinor=0,m_totalMinor=0;
};
}
