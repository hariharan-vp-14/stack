# SmartStock

SmartStock is a professional Windows inventory and sales management desktop application planned with C++20 and Qt 6.

## Phase 1: Environment and Initial Window

The initial project is configured with CMake and Ninja for a 64-bit MinGW Qt 6 desktop application.

### Build

```bat
scripts\build.bat
```

Or:

```bat
"C:\Program Files\CMake\bin\cmake.exe" --preset mingw-debug
"C:\Program Files\CMake\bin\cmake.exe" --build --preset mingw-debug
```

### Run

```bat
scripts\run.bat
```

### Temporary database

By default, SmartStock uses:

```text
%APPDATA%\SmartStock\SmartStock\SmartStock.db
```

To launch against an isolated test database, use:

```bat
SmartStock.exe --database-path "C:\Temp\SmartStock-test.db"
```

The configured directory is created automatically. An existing test database is never deleted
by the application. The same setting can be provided through the
`SMARTSTOCK_DATABASE_PATH` environment variable.

The application should open a Qt desktop window titled **SmartStock - Inventory & Sales Management**.

## Planned Architecture

The repository follows a layered MVC and repository architecture:

- Presentation: Qt Widgets
- Controllers: UI-to-service coordination
- Services: business rules
- Repositories: parameterized SQL operations
- Database: SQLite through Qt SQL
