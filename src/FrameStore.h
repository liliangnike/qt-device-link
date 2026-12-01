#pragma once

#include <QString>

class FrameStore
{
public:
    FrameStore() = default;
    ~FrameStore();

    bool open();
    void close();

private:
    static constexpr const char* kConnectionName = "devicelink";

    QString m_lastError;
};