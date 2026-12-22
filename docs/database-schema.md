# SmartStock Database Schema Design

## 1. Design Overview

This document describes the proposed initial SQLite business schema. It is design-only:
no business table, migration, or seed data has been created.

The schema uses:

- SQLite `INTEGER` primary keys.
- Monetary values in integer minor currency units.
- Whole-unit integer stock quantities.
- UTC ISO-8601 timestamps using `TEXT`.
- Parameterized SQL and explicit transactions for future write operations.
- Enforced foreign keys through the existing DatabaseManager.
- Restrictive or controlled deletion behavior so historical business records are preserved.

All timestamps use the UTC form `YYYY-MM-DDTHH:MM:SS.mmmZ` unless a column is explicitly described otherwise.

## 2. Proposed Tables

The proposed business tables are:

1. `roles`
2. `users`
3. `categories`
4. `products`
5. `suppliers`
6. `customers`
7. `purchases`
8. `purchase_items`
9. `sales`
10. `sale_items`
11. `payments`
12. `refunds`
13. `sales_returns`
14. `sales_return_items`
15. `purchase_returns`
16. `purchase_return_items`
17. `inventory_movements`
18. `invoices`
19. `credit_notes`
20. `supplier_credits`
21. `stock_adjustment_requests`
22. `invoice_sequences`
23. `audit_logs`
24. `app_settings`

`schema_migrations` remains the migration infrastructure table and is not a business-table migration.

## 3. Authentication and Employees

### roles

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Role identifier |
| `name` | TEXT | NOT NULL, UNIQUE | `ADMIN` or `EMPLOYEE` |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |

This small table prevents misspelled role names and supports future role expansion. The application authorization rules still accept only `ADMIN` and `EMPLOYEE` in the initial release.

### users

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | User identifier |
| `full_name` | TEXT | NOT NULL | Employee or account name |
| `email` | TEXT | NOT NULL, UNIQUE | Login identifier |
| `password_hash` | TEXT | NOT NULL | PBKDF2-HMAC-SHA256 derived key |
| `password_salt` | TEXT | NOT NULL | Unique per-user salt |
| `role_id` | INTEGER | NOT NULL, FK `roles(id)` | Assigned role |
| `is_active` | INTEGER | NOT NULL, DEFAULT 1, CHECK 0 or 1 | Account status |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_users_role_id(role_id)`
- `idx_users_is_active(is_active)`

Deletion: never hard-delete a user with historical actions. Deactivate the account using `is_active`.

## 4. Categories and Products

### categories

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Category identifier |
| `name` | TEXT | NOT NULL, UNIQUE | Category name |
| `description` | TEXT | NULL | Optional description |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

### products

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Product identifier |
| `category_id` | INTEGER | NOT NULL, FK `categories(id)`, RESTRICT | Product category |
| `sku` | TEXT | NOT NULL, UNIQUE | Unique stock keeping unit |
| `name` | TEXT | NOT NULL | Product name |
| `description` | TEXT | NULL | Optional description |
| `purchase_price_minor` | INTEGER | NOT NULL, CHECK >= 0 | Latest or base purchase price |
| `selling_price_minor` | INTEGER | NOT NULL, CHECK >= 0 | Default selling price |
| `stock_quantity` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Maintained stock quantity |
| `minimum_stock_level` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Low-stock threshold |
| `is_active` | INTEGER | NOT NULL, DEFAULT 1, CHECK 0 or 1 | Product availability |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_products_category_id(category_id)`
- `idx_products_is_active(is_active)`
- `idx_products_name(name)`

Stock quantity is a maintained summary cache. It must be changed only as part of a stock transaction that also creates an `inventory_movements` record. Direct UI or repository updates are not sufficient. The initial design assumes whole units.

Category deletion should use `RESTRICT` while products reference it.

## 5. Suppliers and Customers

### suppliers

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Supplier identifier |
| `name` | TEXT | NOT NULL | Supplier name |
| `contact_person` | TEXT | NULL | Contact name |
| `phone` | TEXT | NULL | Contact phone |
| `email` | TEXT | NULL | Contact email |
| `address` | TEXT | NULL | Business address |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |
| `is_active` | INTEGER | NOT NULL, DEFAULT 1, CHECK 0 or 1 | Soft-deactivation status |

Index:

- `idx_suppliers_name(name)`

### customers

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Customer identifier |
| `name` | TEXT | NOT NULL | Customer name |
| `phone` | TEXT | NULL | Contact phone |
| `email` | TEXT | NULL | Contact email |
| `address` | TEXT | NULL | Customer address |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |
| `is_active` | INTEGER | NOT NULL, DEFAULT 1, CHECK 0 or 1 | Soft-deactivation status |

Indexes:

- `idx_customers_name(name)`
- `idx_customers_phone(phone)`

Supplier and customer records should be retained; deletion should use `RESTRICT` or application-managed deactivation if business history exists.

## 6. Purchases and Purchase Items

### purchases

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Internal purchase identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | User-visible purchase reference |
| `supplier_id` | INTEGER | NOT NULL, FK `suppliers(id)`, RESTRICT | Purchasing supplier |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee creating the purchase |
| `purchase_date` | TEXT | NOT NULL | Purchase/receipt date in UTC |
| `status` | TEXT | NOT NULL, CHECK `DRAFT`, `ORDERED`, `RECEIVED`, or `CANCELLED` | Purchase lifecycle |
| `subtotal_minor` | INTEGER | NOT NULL, CHECK >= 0 | Sum of item line totals |
| `discount_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Purchase discount |
| `tax_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Purchase tax |
| `total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Subtotal less discount plus tax |
| `notes` | TEXT | NULL | Optional notes |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_purchases_supplier_id(supplier_id)`
- `idx_purchases_status(status)`
- `idx_purchases_purchase_date(purchase_date)`
- `idx_purchases_created_by(created_by)`

### purchase_items

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Line identifier |
| `purchase_id` | INTEGER | NOT NULL, FK `purchases(id)`, CASCADE | Parent purchase |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Purchased product |
| `quantity` | INTEGER | NOT NULL, CHECK > 0 | Whole units purchased |
| `unit_cost_minor` | INTEGER | NOT NULL, CHECK >= 0 | Purchase cost per unit |
| `line_total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Quantity times unit cost |

Unique:
- Completed and draft purchases may contain multiple lines for the same product.
  - There is intentionally no `(purchase_id, product_id)` uniqueness constraint.
  - If duplicate product lines are permitted, application logic should merge or preserve them explicitly.

Index:

- `idx_purchase_items_product_id(product_id)`

Inventory stock increases only when a purchase is received successfully. Cancellation after receipt requires a controlled return/stock adjustment and must not silently alter historical lines.

## 7. Sales and Sale Items

### sales

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Internal sale identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | User-visible sale reference |
| `customer_id` | INTEGER | NULL, FK `customers(id)`, RESTRICT | Customer; null permits walk-in sale |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee processing the sale |
| `sale_date` | TEXT | NOT NULL | Sale timestamp in UTC |
| `status` | TEXT | NOT NULL, CHECK `COMPLETED` or `CANCELLED` | Sale lifecycle |
| `subtotal_minor` | INTEGER | NOT NULL, CHECK >= 0 | Item subtotal |
| `discount_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Sale discount |
| `tax_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Sale tax |
| `total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Final sale total |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_sales_customer_id(customer_id)`
- `idx_sales_status(status)`
- `idx_sales_sale_date(sale_date)`
- `idx_sales_created_by(created_by)`

### sale_items

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Line identifier |
| `sale_id` | INTEGER | NOT NULL, FK `sales(id)`, CASCADE | Parent sale |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Sold product |
| `quantity` | INTEGER | NOT NULL, CHECK > 0 | Whole units sold |
| `unit_price_minor` | INTEGER | NOT NULL, CHECK >= 0 | Product selling price |
| `line_total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Quantity times unit price |

Unique:
- Completed and draft sales may contain multiple lines for the same product.
  - There is intentionally no `(sale_id, product_id)` uniqueness constraint.
  - Lines represent distinct quantity, price, discount or fulfillment entries.

Index:

- `idx_sale_items_product_id(product_id)`

The sale and inventory deduction must execute atomically. Stock availability is checked inside the transaction before the stock summary is changed and before the inventory movement is inserted.

## 8. Payments

### payments

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Payment identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | Payment reference |
| `sale_id` | INTEGER | NULL, FK `sales(id)`, RESTRICT | Associated sale |
| `purchase_id` | INTEGER | NULL, FK `purchases(id)`, RESTRICT | Associated purchase |
| `amount_minor` | INTEGER | NOT NULL, CHECK > 0 | Paid amount |
| `payment_method` | TEXT | NOT NULL, CHECK `CASH`, `CARD`, `BANK_TRANSFER`, or `OTHER` | Payment method |
| `status` | TEXT | NOT NULL, CHECK `COMPLETED`, `PENDING`, `FAILED`, or `VOIDED` | Payment status |
| `paid_at` | TEXT | NOT NULL | UTC payment timestamp |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Recording employee |

Constraints:

- `CHECK ((sale_id IS NOT NULL AND purchase_id IS NULL) OR (sale_id IS NULL AND purchase_id IS NOT NULL))`
- `CHECK (status IN ('PENDING', 'COMPLETED', 'FAILED', 'VOIDED'))`
- `CHECK (payment_method IN ('CASH', 'CARD', 'BANK_TRANSFER', 'OTHER'))`
- `idx_payments_sale_id(sale_id)`
- `idx_payments_purchase_id(purchase_id)`
- `idx_payments_paid_at(paid_at)`

Multiple payments may reference the same sale or purchase. Partial payments are supported by summing completed payments against the transaction total. Pending or failed payments are not included in the amount paid. `VOIDED` means that a payment was reversed before completion or otherwise cancelled without changing its historical record.

Refunds are separate records and are never negative payment rows. Each refund references the original payment, and may apply only against a completed payment.

### payment_refunds

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Refund identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | Refund reference |
| `original_payment_id` | INTEGER | NOT NULL, FK `payments(id)`, RESTRICT | Payment being refunded |
| `amount_minor` | INTEGER | NOT NULL, CHECK > 0 | Refunded amount |
| `refund_method` | TEXT | NOT NULL, CHECK `CASH`, `CARD`, `BANK_TRANSFER`, or `OTHER` | Refund method |
| `status` | TEXT | NOT NULL, CHECK `PENDING`, `COMPLETED`, or `FAILED` | Refund status |
| `reason` | TEXT | NOT NULL | Refund reason |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee creating the refund |
| `processed_at` | TEXT | NULL | UTC completion timestamp |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |

Indexes:

- `idx_payment_refunds_original_payment_id(original_payment_id)`
- `idx_payment_refunds_status(status)`

Refund history is append-only. A refund cannot exceed the remaining refundable amount of the original completed payment. Aggregate refund validation and status changes occur inside the payment transaction.

Refund transaction rules:

- The original payment must have status `COMPLETED`.
- Sum `COMPLETED` refunds for the original payment plus the proposed refund.
- Reject the operation if the sum exceeds `payments.amount_minor`.
- `PENDING` and `FAILED` refund records remain in history and do not reduce the refundable balance.
- Refund status changes and refund amount validation occur in one transaction.
- Voiding or cancelling a payment after refunds requires a separate approved correction; it must not silently alter historical payment or refund records.

Overpayment prevention:

- Sum existing `COMPLETED` payments for the transaction plus a proposed payment.
- Reject if the sum exceeds the transaction total.
- Pending and failed payments do not count as completed and must remain in history.
- A voided payment does not reduce or rewrite historical totals; aggregate balances are recalculated from status and amount.
- Overpayments are prohibited unless an explicit future business rule adds a separate transaction and authorization model.

## 9. Returns

### sales_returns

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Sales return identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | Sales return reference |
| `sale_id` | INTEGER | NOT NULL, FK `sales(id)`, RESTRICT | Original sale |
| `status` | TEXT | NOT NULL, CHECK `DRAFT`, `PENDING_ACCEPTANCE`, `COMPLETED`, `CANCELLED`, or `EXPIRED` | Return lifecycle |
| `return_date` | TEXT | NOT NULL | UTC physical acceptance date when completed |
| `expires_at` | TEXT | NULL | UTC expiration for a pending request |
| `subtotal_minor` | INTEGER | NOT NULL, CHECK >= 0 | Return item subtotal |
| `tax_minor` | INTEGER | NOT NULL, CHECK >= 0 | Return tax |
| `total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Refunded return total |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee creating the return |
| `reason` | TEXT | NULL | Return reason |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_sales_returns_sale_id(sale_id)`
- `idx_sales_returns_status(status)`
- `idx_sales_returns_return_date(return_date)`
- `idx_sales_returns_pending_expiration(status, expires_at)`

### sales_return_items

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Return line identifier |
| `sales_return_id` | INTEGER | NOT NULL, FK `sales_returns(id)`, RESTRICT | Parent sales return |
| `sale_item_id` | INTEGER | NOT NULL, FK `sale_items(id)`, RESTRICT | Original sold line |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Returned product |
| `quantity` | INTEGER | NOT NULL, CHECK > 0 | Whole units physically accepted |
| `unit_price_minor` | INTEGER | NOT NULL, CHECK >= 0 | Original or credited unit price |
| `line_total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Quantity times unit price |

Index:

- `idx_sales_return_items_product_id(product_id)`

### purchase_returns

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Purchase return identifier |
| `reference_number` | TEXT | NOT NULL, UNIQUE | Purchase return reference |
| `purchase_id` | INTEGER | NOT NULL, FK `purchases(id)`, RESTRICT | Original purchase |
| `status` | TEXT | NOT NULL, CHECK `DRAFT`, `COMPLETED`, or `CANCELLED` | Return lifecycle |
| `return_date` | TEXT | NOT NULL | UTC dispatch date when completed |
| `subtotal_minor` | INTEGER | NOT NULL, CHECK >= 0 | Return item subtotal |
| `tax_minor` | INTEGER | NOT NULL, CHECK >= 0 | Return tax |
| `total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Return value |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee creating the return |
| `reason` | TEXT | NULL | Return reason |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_purchase_returns_purchase_id(purchase_id)`
- `idx_purchase_returns_status(status)`
- `idx_purchase_returns_return_date(return_date)`

### purchase_return_items

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Return line identifier |
| `purchase_return_id` | INTEGER | NOT NULL, FK `purchase_returns(id)`, RESTRICT | Parent purchase return |
| `purchase_item_id` | INTEGER | NOT NULL, FK `purchase_items(id)`, RESTRICT | Original purchased line |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Returned product |
| `quantity` | INTEGER | NOT NULL, CHECK > 0 | Whole units returned |
| `unit_cost_minor` | INTEGER | NOT NULL, CHECK >= 0 | Original or credited unit cost |
| `line_total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Quantity times unit cost |

Index:

- `idx_purchase_return_items_product_id(product_id)`

### supplier_credits

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Supplier credit identifier |
| `credit_number` | TEXT | NOT NULL, UNIQUE | Supplier credit reference |
| `purchase_id` | INTEGER | NOT NULL, FK `purchases(id)`, RESTRICT | Original purchase |
| `purchase_return_id` | INTEGER | NOT NULL, FK `purchase_returns(id)`, RESTRICT | Related purchase return |
| `supplier_id` | INTEGER | NOT NULL, FK `suppliers(id)`, RESTRICT | Crediting supplier |
| `resolution_type` | TEXT | NOT NULL, CHECK `SUPPLIER_REFUND` or `SUPPLIER_CREDIT` | Resolution selected |
| `amount_minor` | INTEGER | NOT NULL, CHECK > 0 | Credit or refund amount |
| `status` | TEXT | NOT NULL, CHECK `PENDING`, `COMPLETED`, or `FAILED` | Resolution status |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Recording employee |
| `processed_at` | TEXT | NULL | UTC completion timestamp |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |

Indexes:

- `idx_supplier_credits_purchase_id(purchase_id)`
- `idx_supplier_credits_purchase_return_id(purchase_return_id)`
- `idx_supplier_credits_supplier_id(supplier_id)`
- `idx_supplier_credits_status(status)`

A completed purchase return may create exactly one or multiple supplier credits/settlements under an explicitly approved supplier resolution. Each settlement remains linked to the original purchase and purchase return. Pending and failed supplier resolutions remain in history and do not alter stock again. Supplier credit and refund totals must be validated transactionally when resolved.

**Implementation status:** Deferred. No `supplier_credits` table is created by the current migrations. It should be a future migration when supplier refund/credit settlement behavior is implemented.

Completed sales returns increase stock only after physical acceptance. Purchase returns decrease stock after the return is completed. All return stock operations use the same transaction as the return record and the associated inventory movement:

1. Validate the original transaction line and already-returned quantity.
2. Validate total return quantity does not exceed the eligible original quantity.
3. Re-read and lock the product row.
4. For sales returns, add the accepted quantity.
5. For purchase returns, subtract the returned quantity and reject negative stock.
6. Insert the corresponding return item and inventory movement.
7. Create or preserve the associated credit note/refund record as applicable.
8. Commit atomically or roll back every change.

When a sales return enters `PENDING_ACCEPTANCE`, set `expires_at` to UTC now plus the configured pending-return period, initially 7 calendar days. Expiration is a status transition that does not change stock or return items. A scheduled or application-level expiration process may set pending status to `EXPIRED` only outside the acceptance transaction. Only `COMPLETED` sales returns update inventory. A pending request whose `expires_at` has passed cannot become completed or increase stock.

## 10. Inventory Movements

### Stock integrity rules

The stock balance and movement history are two representations of the same operation:

1. Start a database transaction.
2. Lock or re-read the affected product row.
3. Validate that the product is active if applicable.
4. Calculate `quantity_after = quantity_before + quantity_change`.
5. Reject the operation if `quantity_after < 0`.
6. Insert the corresponding `inventory_movements` row.
7. Update `products.stock_quantity` to `quantity_after`.
8. Commit only after all related business, item, payment or return changes succeed.

SQLite concurrent writers should use short transactions and `PRAGMA busy_timeout = 5000`. Stock-changing transactions must update the product row before movement insertion or otherwise use a transaction-level lock pattern that prevents stale quantities. The application must re-read the current value inside the write transaction and never rely on a stale cached stock value.

Database triggers may add defense-in-depth, but application transactions remain responsible for the complete purchase, sale, return or adjustment boundary. A trigger should not replace transaction validation.

Migration 11 adds `inventory_stock_update_tokens` so a product stock update must correspond to an unconsumed movement token with matching before/after quantities. The guard is strengthened against normal application operations and accidental direct SQL updates, but SQLite cannot protect a database file from arbitrary direct database access. A process with write access to the database file can bypass application protections. Opening movements are created automatically only for positive initial quantities on newly inserted products. Existing historical products are not assigned invented opening movements.

Recommended movement constraints:

- `quantity_change != 0`
- `quantity_after >= 0`
- A manual adjustment must have `reason IS NOT NULL AND TRIM(reason) <> ''`.
- Purchase receipts require a positive change and a purchase reference.
- Sales require a negative change and a sale reference.
- Physically accepted sales returns require a positive change and a sales return reference.
- Purchase returns require a negative change and a purchase return reference.
- Movement type and reference fields must agree through application validation.

Inventory movements are append-only:

- No update or delete operation is permitted in normal application behavior.
- Reversals use a compensating movement with a reference to the original operation.
- A movement cannot be deleted because a sale or purchase record was subsequently cancelled.

### inventory_movements

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Movement identifier |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Affected product |
| `movement_type` | TEXT | NOT NULL, CHECK `PURCHASE_RECEIPT`, `SALE`, `SALE_RETURN`, `PURCHASE_RETURN`, `MANUAL_ADJUSTMENT`, or `CYCLE_COUNT` | Movement category |
| `quantity_change` | INTEGER | NOT NULL, CHECK != 0 | Signed whole-unit quantity change |
| `quantity_after` | INTEGER | NOT NULL, CHECK >= 0 | Resulting quantity after movement |
| `purchase_id` | INTEGER | NULL, FK `purchases(id)`, RESTRICT | Purchase receipt reference |
| `sale_id` | INTEGER | NULL, FK `sales(id)`, RESTRICT | Sale reference |
| `sales_return_id` | INTEGER | NULL, FK `sales_returns(id)`, RESTRICT | Sales return reference |
| `purchase_return_id` | INTEGER | NULL, FK `purchase_returns(id)`, RESTRICT | Purchase return reference |
| `adjustment_reference` | TEXT | NULL | External or manual adjustment reference |
| `stock_adjustment_request_id` | INTEGER | NULL, FK `stock_adjustment_requests(id)`, RESTRICT | Approved manual adjustment |
| `reason` | TEXT | NULL | Required for manual adjustment |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | User creating the movement |
| `created_at` | TEXT | NOT NULL | UTC timestamp |

Indexes:

- `idx_inventory_movements_product_id(product_id)`
- `idx_inventory_movements_movement_type(movement_type)`
- `idx_inventory_movements_created_at(created_at)`
- `idx_inventory_movements_purchase_id(purchase_id)`
- `idx_inventory_movements_sale_id(sale_id)`
- `idx_inventory_movements_sales_return_id(sales_return_id)`
- `idx_inventory_movements_purchase_return_id(purchase_return_id)`
- `idx_inventory_movements_stock_adjustment_request_id(stock_adjustment_request_id)`

Manual adjustments are the only non-transactional stock correction path and must require an authorized user and reason. Purchase receipts add stock, sales subtract stock, sale returns add stock, purchase returns subtract stock, and cycle counts use a signed difference to the actual count.

The schema may use a SQLite trigger to prevent a quantity-changing update that bypasses movement insertion, but trigger behavior is not implemented in this design task.

### stock_adjustment_requests

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Adjustment request identifier |
| `product_id` | INTEGER | NOT NULL, FK `products(id)`, RESTRICT | Product to adjust |
| `requested_quantity_change` | INTEGER | NOT NULL, CHECK != 0 | Requested signed quantity change |
| `reason` | TEXT | NOT NULL | Required adjustment reason |
| `requested_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Requesting employee |
| `approved_by` | INTEGER | NULL, FK `users(id)`, RESTRICT | Administrator approving the request |
| `status` | TEXT | NOT NULL, CHECK `PENDING_APPROVAL`, `APPROVED`, `REJECTED`, or `COMPLETED` | Approval lifecycle |
| `threshold_quantity_units` | INTEGER | NOT NULL, CHECK >= 0 | Configured absolute adjustment threshold used |
| `requested_at` | TEXT | NOT NULL | UTC request timestamp |
| `approved_at` | TEXT | NULL | UTC approval timestamp |

Indexes:

- `idx_stock_adjustment_requests_product_id(product_id)`
- `idx_stock_adjustment_requests_requested_by(requested_by)`
- `idx_stock_adjustment_requests_status(status)`

Small adjustments may be completed by an authorized employee. Adjustments whose absolute quantity change exceeds the configurable threshold require an administrator approval record. The approved request and inventory movement must be committed in one transaction. Rejected or pending requests never change stock.

## 11. Invoices

### invoices

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Invoice identifier |
| `invoice_number` | TEXT | NOT NULL, UNIQUE | Printable invoice number |
| `sale_id` | INTEGER | NOT NULL, UNIQUE, FK `sales(id)`, RESTRICT | Associated sale |
| `issue_date` | TEXT | NOT NULL | UTC invoice issue date |
| `due_date` | TEXT | NULL | Optional UTC due date |
| `status` | TEXT | NOT NULL, CHECK `DRAFT`, `ISSUED`, `PAID`, `PARTIALLY_PAID`, `OVERDUE`, `VOIDED`, or `CANCELLED` | Invoice status |
| `subtotal_minor` | INTEGER | NOT NULL, CHECK >= 0 | Invoice subtotal |
| `discount_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Invoice discount |
| `tax_minor` | INTEGER | NOT NULL, DEFAULT 0, CHECK >= 0 | Invoice tax |
| `total_minor` | INTEGER | NOT NULL, CHECK >= 0 | Invoice total |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Indexes:

- `idx_invoices_status(status)`
- `idx_invoices_issue_date(issue_date)`
- `idx_invoices_due_date(due_date)`

Invoice totals should match the associated sale totals. Invoice status is derived or maintained through payment processing, never based on local floating-point calculations.

An original invoice is created only for a completed sale. Issued invoices are immutable; corrections or refunds use credit notes. Invoice numbers are generated sequentially while holding the sale/invoice transaction, and the configured prefix is read from `app_settings`.

### credit_notes

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Credit note identifier |
| `credit_note_number` | TEXT | NOT NULL, UNIQUE | Sequential credit note number |
| `invoice_id` | INTEGER | NOT NULL, FK `invoices(id)`, RESTRICT | Original invoice |
| `sale_return_id` | INTEGER | NULL, FK `sales_returns(id)`, RESTRICT | Associated physical sales return |
| `payment_refund_id` | INTEGER | NULL, FK `payment_refunds(id)`, RESTRICT | Associated refund |
| `issue_date` | TEXT | NOT NULL | UTC issue date |
| `amount_minor` | INTEGER | NOT NULL, CHECK > 0 | Credited amount |
| `reason` | TEXT | NOT NULL | Correction or refund reason |
| `status` | TEXT | NOT NULL, CHECK `ISSUED` or `VOIDED` | Credit note lifecycle |
| `created_by` | INTEGER | NOT NULL, FK `users(id)`, RESTRICT | Employee issuing the note |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |

Indexes:

- `idx_credit_notes_invoice_id(invoice_id)`
- `idx_credit_notes_issue_date(issue_date)`
- `idx_credit_notes_status(status)`

Credit notes are append-only and preserve original invoice history. No original invoice amount or invoice status is overwritten; the displayed balance and credit balance are derived from invoice totals, payments and issued credit notes.

Credit-note validation rules:

- Sum issued, non-voided credit notes for the original invoice.
- Reject if the proposed credit-note amount plus that sum exceeds `invoices.total_minor`.
- Preserve the original invoice row and original total.
- Credit notes linked to a payment refund or sales return must not duplicate the same eligible amount outside one approved transaction.

### invoice_sequences

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `sequence_key` | TEXT | PRIMARY KEY | Constant sequence key, initially `INVOICE` |
| `prefix` | TEXT | NOT NULL | Configured invoice prefix |
| `next_number` | INTEGER | NOT NULL, CHECK > 0 | Next globally sequential number |
| `updated_at` | TEXT | NOT NULL | UTC sequence update timestamp |

Invoice numbering rules:

- Invoice numbers are allocated globally and monotonically from `INVOICE` sequence state.
- The sequence is incremented and the invoice row inserted in the same transaction.
- No annual or monthly reset is permitted.
- Failed invoice creation rolls back the sequence increment.
- Cancelled, failed or voided invoice issuance does not reuse or renumber the allocated value.
- The formatted invoice number is unique and immutable after creation.

## 12. Transaction Lifecycle

### Draft and completed records

Draft purchases and sales may be edited or deleted only while all of the following hold:

- Status is `DRAFT`.
- No inventory movement has been created.
- No payment or invoice has been issued.
- No return or refund has been recorded.

Draft item lines may be replaced or deleted inside a transaction. Once a purchase is received or a sale is completed:

- The header and item records are immutable.
- No direct edit or delete operation is permitted.
- Corrections use returns, credit notes, refunds or compensating inventory movements.
- The original audit trail remains available.

Purchase and sale totals must be recomputed from item lines and application tax settings inside completion transactions. Completion should reject line totals or totals that do not match.

### Tax and currency

- Monetary values use integer minor units.
- Tax percentages use integer basis points.
- The configured currency exponent and tax basis points are read from `app_settings` or equivalent typed application settings.
- Totals are calculated with integer arithmetic and are snapshotted on purchase, sale, item and invoice records.

### Purchase return and sale return lifecycle

Sales returns begin as `DRAFT`, may wait in `PENDING_ACCEPTANCE`, then become `COMPLETED` only after physical acceptance. Cancellation is terminal and no inventory change occurs. Purchase returns begin as `DRAFT`, become `COMPLETED` when goods leave the inventory, or become `CANCELLED`.

Completed return records and return items are immutable.

## 13. Audit Logs

### audit_logs

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `id` | INTEGER | PRIMARY KEY | Audit entry identifier |
| `user_id` | INTEGER | NULL, FK `users(id)`, RESTRICT | Acting user, null for system actions |
| `action` | TEXT | NOT NULL | Action name, such as LOGIN or PRICE_UPDATE |
| `entity_type` | TEXT | NOT NULL | Affected entity type |
| `entity_id` | INTEGER | NULL | Affected entity identifier |
| `details` | TEXT | NULL | Relevant structured or textual details |
| `created_at` | TEXT | NOT NULL | UTC event timestamp |

Indexes:

- `idx_audit_logs_user_id(user_id)`
- `idx_audit_logs_action(action)`
- `idx_audit_logs_entity(entity_type, entity_id)`
- `idx_audit_logs_created_at(created_at)`

Audit rows are append-only. There should be no application update or delete operation. `details` should contain no passwords, password hashes, payment-card data, or other secrets.

## 14. Application Settings

### application_settings

| Column | Type | Constraints | Purpose |
|---|---|---|---|
| `key` | TEXT | PRIMARY KEY | Stable setting key |
| `value` | TEXT | NOT NULL | Serialized setting value |
| `value_type` | TEXT | NOT NULL, CHECK STRING/INTEGER/BOOLEAN/JSON | Setting value type |
| `description` | TEXT | NULL | Optional setting description |
| `updated_by` | INTEGER | NULL, FK `users(id)`, RESTRICT | Last user to update the setting |
| `created_at` | TEXT | NOT NULL | UTC creation timestamp |
| `updated_at` | TEXT | NOT NULL | UTC update timestamp |

Example setting keys include business name, currency code, minor-unit exponent, tax percentage in basis points, low-stock threshold, and invoice prefix. Financial configuration values must be text or integer values that can be converted safely; they must not be stored or calculated as floating-point database values.

Additional configurable keys:

- `sales_return_pending_expiration_days` = `7`
- `stock_adjustment_approval_threshold` = absolute whole-unit threshold
- `invoice_prefix` = configured invoice number prefix

## 15. Relationships

```mermaid
erDiagram
    roles ||--o{ users : assigns

    users ||--o{ purchases : creates
    users ||--o{ sales : creates
    users ||--o{ payments : records
    users ||--o{ inventory_movements : creates
    users o|--o{ audit_logs : performs

    categories ||--o{ products : contains
    suppliers ||--o{ purchases : supplies
    customers o|--o{ sales : places

    purchases ||--o{ purchase_items : contains
    products ||--o{ purchase_items : appears_in

    sales ||--o{ sale_items : contains
    products ||--o{ sale_items : appears_in

    sales o|--o| invoices : has
    sales o|--o{ payments : receives
    purchases o|--o{ payments : receives
    payments ||--o{ payment_refunds : may_have
    sales ||--o{ sales_returns : may_have
    sales_returns ||--o{ sales_return_items : contains
    sale_items o|--o{ sales_return_items : returned_from
    products ||--o{ sales_return_items : returned
    purchases ||--o{ purchase_returns : may_have
    purchase_returns ||--o{ purchase_return_items : contains
    purchase_items o|--o{ purchase_return_items : returned_from
    products ||--o{ purchase_return_items : returned
    suppliers ||--o{ supplier_credits : resolves
    purchases ||--o{ supplier_credits : return_credit_for
    purchase_returns o|--o{ supplier_credits : settles
    invoices ||--o{ credit_notes : corrected_by
    sales_returns o|--o{ credit_notes : may_generate
    payment_refunds o|--o{ credit_notes : may_generate

    products ||--o{ inventory_movements : has
    purchases o|--o{ inventory_movements : receipt_records
    sales o|--o{ inventory_movements : sale_records
    sales_returns o|--o{ inventory_movements : return_records
    purchase_returns o|--o{ inventory_movements : return_records
    products ||--o{ stock_adjustment_requests : requested_for
    users o|--o{ stock_adjustment_requests : requests
    users o|--o{ stock_adjustment_requests : approves
    stock_adjustment_requests o|--o| inventory_movements : completed_by

    roles {
        INTEGER id PK
        TEXT name UK
        TEXT created_at
    }
    users {
        INTEGER id PK
        TEXT full_name
        TEXT email UK
        TEXT password_hash
        TEXT password_salt
        INTEGER role_id FK
        INTEGER is_active
        TEXT created_at
        TEXT updated_at
    }
    categories {
        INTEGER id PK
        TEXT name UK
        TEXT description
        TEXT created_at
    }
    products {
        INTEGER id PK
        INTEGER category_id FK
        TEXT sku UK
        TEXT name
        INTEGER purchase_price_minor
        INTEGER selling_price_minor
        INTEGER stock_quantity
        INTEGER minimum_stock_level
        INTEGER is_active
        TEXT created_at
        TEXT updated_at
    }
    suppliers {
        INTEGER id PK
        TEXT name
        TEXT contact_person
        TEXT phone
        TEXT email
        TEXT address
        TEXT created_at
        INTEGER is_active
    }
    customers {
        INTEGER id PK
        TEXT name
        TEXT phone
        TEXT email
        TEXT address
        TEXT created_at
        INTEGER is_active
    }
    purchases {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER supplier_id FK
        INTEGER created_by FK
        TEXT purchase_date
        TEXT status
        INTEGER total_minor
    }
    purchase_items {
        INTEGER id PK
        INTEGER purchase_id FK
        INTEGER product_id FK
        INTEGER quantity
        INTEGER unit_cost_minor
        INTEGER line_total_minor
    }
    sales {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER customer_id FK
        INTEGER created_by FK
        TEXT sale_date
        TEXT status
        INTEGER total_minor
    }
    sale_items {
        INTEGER id PK
        INTEGER sale_id FK
        INTEGER product_id FK
        INTEGER quantity
        INTEGER unit_price_minor
        INTEGER line_total_minor
    }
    payments {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER sale_id FK
        INTEGER purchase_id FK
        INTEGER amount_minor
        TEXT payment_method
        TEXT status
        TEXT paid_at
        INTEGER created_by FK
    }
    inventory_movements {
        INTEGER id PK
        INTEGER product_id FK
        TEXT movement_type
        INTEGER quantity_change
        INTEGER quantity_after
        INTEGER purchase_id FK
        INTEGER sale_id FK
        INTEGER sales_return_id FK
        INTEGER purchase_return_id FK
        TEXT adjustment_reference
        INTEGER stock_adjustment_request_id FK
        INTEGER created_by FK
        TEXT created_at
    }
    invoices {
        INTEGER id PK
        TEXT invoice_number UK
        INTEGER sale_id FK UK
        TEXT issue_date
        TEXT due_date
        TEXT status
        INTEGER total_minor
    }
    payment_refunds {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER original_payment_id FK
        INTEGER amount_minor
        TEXT refund_method
        TEXT status
        TEXT reason
        INTEGER created_by FK
        TEXT processed_at
    }
    sales_returns {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER sale_id FK
        TEXT status
        TEXT return_date
        TEXT expires_at
        INTEGER total_minor
        INTEGER created_by FK
    }
    sales_return_items {
        INTEGER id PK
        INTEGER sales_return_id FK
        INTEGER sale_item_id FK
        INTEGER product_id FK
        INTEGER quantity
        INTEGER line_total_minor
    }
    purchase_returns {
        INTEGER id PK
        TEXT reference_number UK
        INTEGER purchase_id FK
        TEXT status
        TEXT return_date
        INTEGER total_minor
        INTEGER created_by FK
    }
    purchase_return_items {
        INTEGER id PK
        INTEGER purchase_return_id FK
        INTEGER purchase_item_id FK
        INTEGER product_id FK
        INTEGER quantity
        INTEGER line_total_minor
    }
    credit_notes {
        INTEGER id PK
        TEXT credit_note_number UK
        INTEGER invoice_id FK
        INTEGER sale_return_id FK
        INTEGER payment_refund_id FK
        TEXT issue_date
        INTEGER amount_minor
        TEXT status
        INTEGER created_by FK
    }
    supplier_credits {
        INTEGER id PK
        TEXT credit_number UK
        INTEGER purchase_id FK
        INTEGER purchase_return_id FK
        INTEGER supplier_id FK
        TEXT resolution_type
        INTEGER amount_minor
        TEXT status
        INTEGER created_by FK
    }
    stock_adjustment_requests {
        INTEGER id PK
        INTEGER product_id FK
        INTEGER requested_quantity_change
        TEXT reason
        INTEGER requested_by FK
        INTEGER approved_by FK
        TEXT status
        TEXT requested_at
        TEXT approved_at
    }
    invoice_sequences {
        TEXT sequence_key PK
        TEXT prefix
        INTEGER next_number
        TEXT updated_at
    }
    audit_logs {
        INTEGER id PK
        INTEGER user_id FK
        TEXT action
        TEXT entity_type
        INTEGER entity_id
        TEXT details
        TEXT created_at
    }
    app_settings {
        TEXT key PK
        TEXT value
        TEXT updated_at
    }
```

Cardinality summary:

- One role can have many users.
- One category has many products.
- One supplier can have many purchases.
- One customer can have zero or many sales.
- One purchase can have many purchase items.
- One sale can have many sale items.
- One sale can have many payments and one optional invoice.
- One purchase can have many payments.
- One completed payment can have many refund records.
- One sale can have many sales returns.
- One purchase can have many purchase returns.
- One invoice can have many credit notes.
- One purchase return can have supplier refund or credit settlements.
- One stock adjustment request can create one completed inventory movement.
- One product can appear in many purchase, sale, and inventory movement records.
- Audit entries may refer to users and business entities.

## 16. Deletion Strategy

- User: deactivate rather than delete.
- Role: restrict deletion.
- Category: restrict while products exist.
- Supplier/customer: restrict while purchase/sale history exists.
- Product: restrict while referenced by transaction, sale, purchase, or movement records.
- Purchase/sale: restrict deletion for historical records.
- Purchase/sale items: cascade only for a draft parent that has not created stock or payment activity. Completed historical lines use `RESTRICT`.
- Returns and return items: preserve completed history; do not permit hard deletion.
- Payments and refunds: never hard-delete; void or refund while preserving history.
- Supplier credits: preserve completed, pending and failed settlements; never hard-delete.
- Stock adjustment requests: preserve requests and approval decisions; completed adjustments have compensating movements for later reversal.
- Invoice: restrict deletion; void or cancel through status.
- Credit notes: restrict deletion; void where permitted without removing the original record.
- Audit log: append-only.
- App settings: update in place.

## 17. Proposed Migration Plan

1. **Migration 001 - Users and Authentication**
   - Create `roles`, `users`, and authentication indexes.
2. **Migration 002 - Categories and Products**
   - Create `categories` and `products`.
3. **Migration 003 - Suppliers and Customers**
   - Create `suppliers` and `customers`.
4. **Migration 004 - Purchases and Purchase Items**
   - Create `purchases` and `purchase_items`.
5. **Migration 005 - Sales and Sale Items**
   - Create `sales` and `sale_items`.
6. **Migration 006 - Payments and Refunds**
   - Create `payments` and `refunds`.
   - Add payment, refund, status and transaction indexes.
7. **Migration 007 - Sales and Purchase Returns**
   - Create `sales_returns`, `sales_return_items`,
     `purchase_returns`, and `purchase_return_items`.
   - Create `supplier_credits` and supplier settlement indexes.
   - Add return lineage and quantity indexes.
8. **Migration 008 - Invoices and Credit Notes**
   - Create `invoices`, `credit_notes`, and `invoice_sequences`.
   - Add unique invoice and credit-note number indexes.
   - Initialize the global invoice sequence without resetting it.
9. **Migration 009 - Inventory Movements**
   - Create `stock_adjustment_requests` and `inventory_movements`.
   - Add inventory integrity constraints, indexes and compensating-movement rules.
10. **Migration 010 - Audit Logs and Settings**
   - Create `audit_logs` and `application_settings`.
11. **Migration 011 - Inventory Integrity Hardening**
   - Add `inventory_stock_update_tokens`.
   - Strengthen opening-stock movements and stock-update tokens.
   - Replace stock-changing lifecycle triggers with sequential balance validation.
   - Add source-reference and negative-stock validation.

This order satisfies the primary foreign-key dependencies. Users must exist before purchase, sale, payment, and movement records. Categories must exist before products. Suppliers/customers must exist before purchases/sales. Payments can follow purchases and sales.

## 18. Important Design Decisions

- Floating-point arithmetic is not used for monetary values.
- Stock quantities are whole units.
- Sales and purchases contain redundant totals for efficient reporting, but item line totals remain the source used to validate aggregate totals.
- Sale prices and purchase costs are snapshotted on each line.
- `stock_quantity` is a maintained summary and must be changed with an inventory movement in the same transaction.
- Negative stock is not permitted in the initial design.
- Multiple payments support partial payment and over multiple methods.
- Pending, completed, failed and voided payments are preserved rather than overwritten.
- Refunds use separate append-only records linked to original payments.
- Sales returns and purchase returns use dedicated headers and item records.
- Every completed stock-changing return has a corresponding inventory movement.
- Original invoices remain issued and immutable; corrections use credit notes.
- Draft purchases and sales are editable; completed records are immutable.
- Suppliers and customers use soft deactivation.
- Tax calculations use integer basis points.
- Walk-in sales are supported by an optional customer.
- Historical purchases and sales are retained.
- Passwords are represented only as derived password hashes and unique salts.

## 19. Unresolved Design Questions

No unresolved decisions remain for the seven business rules listed in this architecture finalization. Implementation-level formatting details, such as exact visual invoice and credit-note number presentation, do not alter the resolved sequence or balance rules and may be defined when the UI is implemented.
