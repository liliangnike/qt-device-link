#pragma once

#include <QString>

class FrameStore
{
public:
    FrameStore() = default;
    ~FrameStore() = default;

    bool open();
    void close();
    bool isOpen() const;
    QString getLastError() const;
    QString getDatabasePath() const;

private:
    bool ensureSchema();
    static constexpr const char* kConnectionName = "devicelink";

    QString m_dbPath;
    QString m_lastError;
};