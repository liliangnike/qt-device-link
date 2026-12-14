#pragma once

#include <QString>
#include <QByteArray>
#include <QtGlobal>
#include <QVector>

struct StoredFrame {
    quint64 id = 0;
    QString ts;
    QString channel;
    quint16 len = 0;
    QByteArray payload;
    QString hex;
};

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
    QVector<StoredFrame> fetchRecent(int limit);
    bool exportAllFramesToCsv(const QString &filePath);

private:
    bool ensureSchema();
    static constexpr const char* kConnectionName = "devicelink";

    QString m_dbPath;
    QString m_lastError;
};