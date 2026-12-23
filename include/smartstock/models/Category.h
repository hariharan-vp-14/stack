#pragma once

#include <QString>

namespace smartstock {

class Category
{
public:
    Category() = default;
    Category(
        int id,
        QString name,
        QString description,
        bool isActive,
        QString createdAt,
        QString updatedAt);

    [[nodiscard]] int id() const;
    [[nodiscard]] const QString& name() const;
    [[nodiscard]] const QString& description() const;
    [[nodiscard]] bool isActive() const;
    [[nodiscard]] const QString& createdAt() const;
    [[nodiscard]] const QString& updatedAt() const;

    void setId(int id);
    void setName(QString name);
    void setDescription(QString description);
    void setIsActive(bool isActive);
    void setCreatedAt(QString createdAt);
    void setUpdatedAt(QString updatedAt);

private:
    int m_id = 0;
    QString m_name;
    QString m_description;
    bool m_isActive = true;
    QString m_createdAt;
    QString m_updatedAt;
};

} // namespace smartstock
