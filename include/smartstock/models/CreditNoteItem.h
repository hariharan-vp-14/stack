#pragma once
#include <QString>
namespace smartstock {
class CreditNoteItem {
public:
 CreditNoteItem()=default;
 CreditNoteItem(int id,int creditNoteId,int invoiceItemId,int productId,QString productDescription,int quantity,qlonglong unitSellingPriceMinor,int taxRateBasisPoints,qlonglong discountMinor,qlonglong lineTotalMinor,QString createdAt);
 int id()const; int creditNoteId()const; int invoiceItemId()const; int productId()const;
 const QString&productDescription()const; int quantity()const; qlonglong unitSellingPriceMinor()const;
 int taxRateBasisPoints()const; qlonglong discountMinor()const; qlonglong lineTotalMinor()const; const QString&createdAt()const;
private:
 int m_id=0,m_creditNoteId=0,m_invoiceItemId=0,m_productId=0,m_quantity=0,m_taxRateBasisPoints=0;
 QString m_productDescription,m_createdAt; qlonglong m_unitSellingPriceMinor=0,m_discountMinor=0,m_lineTotalMinor=0;
};
}
