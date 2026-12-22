#pragma once

#include <QString>

namespace smartstock {

class Role
{
public:
    Role() = default;
    Role(int id, QString name, QString description, QString createdAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] const QString& name() const;
    [[nodiscard]] const QString& description() const;
    [[nodiscard]] const QString& createdAt() const;

private:
    int m_id = 0;
    QString m_name;
    QString m_description;
    QString m_createdAt;
};

} // namespace smartstock
