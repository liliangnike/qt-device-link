#pragma once

#include <QString>
#include <QByteArray>
#include <QtGlobal>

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
    bool insertFrame(const QString& channel, quint16 len, const QByteArray& payload);
    bool clearAll();

private:
    bool ensureSchema();
    static constexpr const char* kConnectionName = "devicelink";

    QString m_dbPath;
    QString m_lastError;
};