#pragma once
#include <QString>
namespace smartstock {
class CreditNote {
public:
 CreditNote()=default;
 CreditNote(int id,QString creditNoteNumber,int invoiceId,int customerId,int saleReturnId,int refundId,QString issueDate,QString status,qlonglong subtotalMinor,qlonglong taxMinor,qlonglong discountMinor,qlonglong amountMinor,QString reason,QString notes,int createdBy,QString createdAt);
 int id()const; const QString&creditNoteNumber()const; int invoiceId()const; int customerId()const; int saleReturnId()const; int refundId()const;
 const QString&issueDate()const; const QString&status()const; qlonglong subtotalMinor()const; qlonglong taxMinor()const;
 qlonglong discountMinor()const; qlonglong amountMinor()const; const QString&reason()const; const QString&notes()const;
 int createdBy()const; const QString&createdAt()const;
private:
 int m_id=0,m_invoiceId=0,m_customerId=0,m_saleReturnId=0,m_refundId=0,m_createdBy=0;
 QString m_creditNoteNumber,m_issueDate,m_status,m_reason,m_notes,m_createdAt;
 qlonglong m_subtotalMinor=0,m_taxMinor=0,m_discountMinor=0,m_amountMinor=0;
};
}
