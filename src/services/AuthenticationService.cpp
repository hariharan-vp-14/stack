#include "smartstock/services/AuthenticationService.h"
#include "smartstock/repositories/RoleRepository.h"
#include "smartstock/repositories/UserRepository.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>

namespace smartstock {
namespace {
constexpr int iterations = 600000;
constexpr int saltSize = 16;
constexpr int digestSize = 32;
const QString prefix = QStringLiteral("pbkdf2-sha256:600000:");

QByteArray randomSalt()
{
    QByteArray salt(saltSize, char(0));
    for (int i = 0; i < saltSize; i += 4) {
        const quint32 value = QRandomGenerator::system()->generate();
        for (int j = 0; j < 4; ++j)
            salt[i + j] = char((value >> (8 * j)) & 0xff);
    }
    return salt;
}

QByteArray derive(const QString& password, const QByteArray& salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,
        password.toUtf8(), salt, iterations, digestSize);
}

bool equalDigest(const QByteArray& a, const QByteArray& b)
{
    if (a.size() != digestSize || b.size() != digestSize) return false;
    unsigned char difference = 0;
    for (int i = 0; i < digestSize; ++i)
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

QString rollbackError(QSqlDatabase& db, const QString& error)
{
    if (!db.rollback())
        return error + QStringLiteral(" Rollback failed: %1").arg(db.lastError().text());
    return error;
}
}

AuthenticationService::AuthenticationService(QString connectionName)
    : m_connectionName(std::move(connectionName)) {}

RepositoryResult<bool> AuthenticationService::needsAdministrator() const
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.isOpen()) return RepositoryResult<bool>::failureResult(QStringLiteral("Database is not open."));
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM users")) || !q.next())
        return RepositoryResult<bool>::failureResult(q.lastError().text());
    return RepositoryResult<bool>::successResult(q.value(0).toInt() == 0);
}

RepositoryResult<int> AuthenticationService::createUser(
    const QString& name, const QString& email, const QString& password,
    int roleId, bool active) const
{
    if (password.size() < 12 || password.size() > 1024)
        return RepositoryResult<int>::failureResult(QStringLiteral("Use a password between 12 and 1024 characters."));
    const QByteArray salt = randomSalt();
    const QByteArray digest = derive(password, salt);
    return UserRepository(m_connectionName).createUser(name, email,
        prefix + QString::fromLatin1(digest.toHex()), QString::fromLatin1(salt.toHex()), roleId, active);
}

RepositoryResult<User> AuthenticationService::createFirstAdministrator(
    const QString& name, const QString& email, const QString& password) const
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.isOpen() || !db.transaction())
        return RepositoryResult<User>::failureResult(QStringLiteral("Cannot start account setup."));
    const auto empty = needsAdministrator();
    if (!empty.success || !empty.value)
        return RepositoryResult<User>::failureResult(rollbackError(db,
            QStringLiteral("Initial account setup is unavailable.")));
    const auto role = RoleRepository(m_connectionName).findByName(QStringLiteral("ADMIN"));
    if (!role.success)
        return RepositoryResult<User>::failureResult(rollbackError(db, role.error));
    const auto created = createUser(name, email, password, role.value.id());
    if (!created.success)
        return RepositoryResult<User>::failureResult(rollbackError(db, created.error));
    if (!db.commit())
        return RepositoryResult<User>::failureResult(rollbackError(db, db.lastError().text()));
    return UserRepository(m_connectionName).findById(created.value);
}

RepositoryResult<User> AuthenticationService::authenticate(
    const QString& email, const QString& password) const
{
    const QString invalid = QStringLiteral("Invalid email or password.");
    if (password.size() > 1024) return RepositoryResult<User>::failureResult(invalid);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.isOpen()) return RepositoryResult<User>::failureResult(QStringLiteral("Database is not open."));
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT id, password_hash, password_salt, is_active FROM users WHERE LOWER(email)=LOWER(:email) LIMIT 1"));
    q.bindValue(QStringLiteral(":email"), email.trimmed());
    if (!q.exec()) return RepositoryResult<User>::failureResult(QStringLiteral("Unable to sign in."));
    const bool found = q.next();
    const int id = found ? q.value(0).toInt() : 0;
    const QString stored = found ? q.value(1).toString() : QString();
    const QByteArray salt = found ? QByteArray::fromHex(q.value(2).toByteArray()) : QByteArray(saltSize, char(0));
    const bool active = found && q.value(3).toBool();
    q.finish();
    // Always perform a derivation, including for unknown accounts.
    const QByteArray digest = derive(password, salt.size() == saltSize ? salt : QByteArray(saltSize, char(0)));
    if (!active || !stored.startsWith(prefix) || salt.size() != saltSize ||
        !equalDigest(digest, QByteArray::fromHex(stored.mid(prefix.size()).toLatin1())))
        return RepositoryResult<User>::failureResult(invalid);
    q.prepare(QStringLiteral("UPDATE users SET last_login_at=:now WHERE id=:id AND is_active=1 AND password_hash=:hash"));
    q.bindValue(QStringLiteral(":now"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":hash"), stored);
    if (!q.exec() || q.numRowsAffected() != 1)
        return RepositoryResult<User>::failureResult(QStringLiteral("Unable to complete sign in."));
    return UserRepository(m_connectionName).findById(id);
}


RepositoryResult<void> AuthenticationService::resetPassword(int userId,const QString& password) const
{
    using R=RepositoryResult<void>;
    if (userId<=0 || password.size()<12 || password.size()>1024)
        return R::failureResult(QStringLiteral("Select a user and use a password between 12 and 1024 characters."));
    QSqlDatabase db=QSqlDatabase::database(m_connectionName,false);
    if (!db.isOpen()) return R::failureResult(QStringLiteral("Database is not open."));
    const QByteArray salt=randomSalt();
    const QString hash=prefix+QString::fromLatin1(derive(password,salt).toHex());
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE users SET password_hash=:hash,password_salt=:salt,updated_at=:now WHERE id=:id"));
    q.bindValue(QStringLiteral(":hash"),hash);
    q.bindValue(QStringLiteral(":salt"),QString::fromLatin1(salt.toHex()));
    q.bindValue(QStringLiteral(":now"),QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    q.bindValue(QStringLiteral(":id"),userId);
    if (!q.exec()) return R::failureResult(QStringLiteral("Unable to reset password."));
    if (q.numRowsAffected()!=1) return R::failureResult(QStringLiteral("User was not found."));
    return R::successResult();
}

} // namespace smartstock