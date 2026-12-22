#pragma once

#include <QString>
#include <utility>

namespace smartstock {

template<typename T>
struct RepositoryResult
{
    bool success = false;
    T value{};
    QString error;

    static RepositoryResult<T> successResult(T value)
    {
        return RepositoryResult<T>{true, std::move(value), QString()};
    }

    static RepositoryResult<T> failureResult(QString error)
    {
        return RepositoryResult<T>{false, T{}, std::move(error)};
    }
};

template<>
struct RepositoryResult<void>
{
    bool success = false;
    QString error;

    static RepositoryResult<void> successResult()
    {
        return RepositoryResult<void>{true, QString()};
    }

    static RepositoryResult<void> failureResult(QString error)
    {
        return RepositoryResult<void>{false, std::move(error)};
    }
};

} // namespace smartstock
