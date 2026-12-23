#pragma once
#include <QString>
namespace smartstock {
class PurchaseReturn {
public:
 PurchaseReturn()=default;
 PurchaseReturn(int id,QString referenceNumber,int purchaseId,int supplierId,int createdBy,QString returnDate,QString status,qlonglong subtotalMinor,qlonglong taxMinor,qlonglong discountMinor,qlonglong totalMinor,QString reason,QString notes,QString createdAt,QString updatedAt);
 int id()const; const QString&referenceNumber()const; int purchaseId()const; int supplierId()const; int createdBy()const;
 const QString&returnDate()const; const QString&status()const; qlonglong subtotalMinor()const; qlonglong taxMinor()const;
 qlonglong discountMinor()const; qlonglong totalMinor()const; const QString&reason()const; const QString&notes()const;
 const QString&createdAt()const; const QString&updatedAt()const;
private:
 int m_id=0,m_purchaseId=0,m_supplierId=0,m_createdBy=0; QString m_referenceNumber,m_returnDate,m_status,m_reason,m_notes,m_createdAt,m_updatedAt;
 qlonglong m_subtotalMinor=0,m_taxMinor=0,m_discountMinor=0,m_totalMinor=0;
};
}
