#pragma once
#include <QString>
namespace smartstock {
class PurchaseReturnItem {
public:
 PurchaseReturnItem()=default;
 PurchaseReturnItem(int id,int purchaseReturnId,int purchaseItemId,int productId,int quantity,qlonglong unitCostMinor,int taxRateBasisPoints,qlonglong discountMinor,qlonglong lineTotalMinor,QString createdAt);
 int id()const; int purchaseReturnId()const; int purchaseItemId()const; int productId()const; int quantity()const;
 qlonglong unitCostMinor()const; int taxRateBasisPoints()const; qlonglong discountMinor()const; qlonglong lineTotalMinor()const; const QString&createdAt()const;
private:
 int m_id=0,m_purchaseReturnId=0,m_purchaseItemId=0,m_productId=0,m_quantity=0,m_taxRateBasisPoints=0;
 qlonglong m_unitCostMinor=0,m_discountMinor=0,m_lineTotalMinor=0; QString m_createdAt;
};
}
