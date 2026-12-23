#pragma once
#include <QString>
namespace smartstock {
class SalesReturnItem {
public:
 SalesReturnItem()=default;
 SalesReturnItem(int id,int salesReturnId,int saleItemId,int productId,int quantity,qlonglong unitSellingPriceMinor,int taxRateBasisPoints,qlonglong discountMinor,qlonglong lineTotalMinor,QString createdAt);
 int id()const; int salesReturnId()const; int saleItemId()const; int productId()const; int quantity()const;
 qlonglong unitSellingPriceMinor()const; int taxRateBasisPoints()const; qlonglong discountMinor()const; qlonglong lineTotalMinor()const; const QString&createdAt()const;
private:
 int m_id=0,m_salesReturnId=0,m_saleItemId=0,m_productId=0,m_quantity=0,m_taxRateBasisPoints=0;
 qlonglong m_unitSellingPriceMinor=0,m_discountMinor=0,m_lineTotalMinor=0; QString m_createdAt;
};
}
