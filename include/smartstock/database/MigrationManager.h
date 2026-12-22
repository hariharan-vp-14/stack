#pragma once

#include <QString>
#include <vector>

namespace smartstock {

struct Migration
{
    int version = 0;
    QString name;
    std::vector<QString> statements;
};

class MigrationManager
{
public:
    explicit MigrationManager(QString connectionName = QStringLiteral("smartstock"));

    bool initialize();
    [[nodiscard]] int currentVersion() const;
    [[nodiscard]] std::vector<int> pendingMigrations(
        const std::vector<Migration>& migrations) const;
    [[nodiscard]] bool isMigrationApplied(int version) const;
    bool applyMigrations(const std::vector<Migration>& migrations);
    [[nodiscard]] QString lastError() const;

private:
    bool ensureSchemaMigrationsTable();
    bool migrationIsApplied(int version) const;
    bool applyMigration(const Migration& migration);
    bool recordMigration(const Migration& migration);

    QString m_connectionName;
    QString m_lastError;
};

} // namespace smartstock
