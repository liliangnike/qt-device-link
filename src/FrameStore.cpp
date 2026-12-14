#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QDateTime>
#include <QTextStream>
#include <QStringConverter>

#include "FrameStore.h"

namespace {

QString csvField(const QString &field)
{
    const bool needQuotes = field.contains(QLatin1Char(','))
        || field.contains(QLatin1Char('"'))
        || field.contains(QLatin1Char('\n'))
        || field.contains(QLatin1Char('\r'));
    QString escaped = field;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if(needQuotes)
        return QLatin1Char('"') + escaped + QLatin1Char('"');
    return escaped;
}

} // namespace

QString FrameStore::getDatabasePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if(dir.isEmpty()) {
        dir = QDir::homePath() + QStringLiteral("/.devicelink");
    }
    QDir().mkpath(dir);

    return dir + QStringLiteral("/devicelink.db");
}

bool FrameStore::open()
{
    close();

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kConnectionName);
    m_dbPath = getDatabasePath();
    db.setDatabaseName(m_dbPath);

    if(!db.open()) {
        m_lastError = db.lastError().text();
        QSqlDatabase::removeDatabase(kConnectionName);
        return false;
    }

    if(!ensureSchema()) {
        close();
        return false;
    }

    m_lastError.clear();
    return true;
}

void FrameStore::close()
{
    if(!QSqlDatabase::contains(kConnectionName)) return;

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    if(db.isOpen())
        db.close();

    QSqlDatabase::removeDatabase(kConnectionName);
}

bool FrameStore::isOpen() const
{
    if(!QSqlDatabase::contains(kConnectionName)) return false;

    return QSqlDatabase::database(kConnectionName).isOpen();
}

QString FrameStore::getLastError() const
{
    return m_lastError;
}

bool FrameStore::insertFrame(const QString& channel, quint16 len, const QByteArray& payload)
{
    if(!isOpen()) {
        m_lastError = QStringLiteral("Database not open.");
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO frames (ts, channel, len, payload, hex) "
        "VALUES (?, ?, ?, ?, ?)"));
    query.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    query.addBindValue(channel);
    query.addBindValue(len);
    query.addBindValue(payload);
    query.addBindValue(QString::fromLatin1(payload.toHex(' ')));
    if(!query.exec()) {
        m_lastError = query.lastError().text();
        return false;
    }

    return true;
}

bool FrameStore::clearAll()
{
    if(!isOpen()) {
        m_lastError = QStringLiteral("Database not open.");
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    QSqlQuery query(db);

    if(!query.exec(QStringLiteral("DELETE FROM frames"))) {
        m_lastError = query.lastError().text();
        return false;
    }
    return true;
}

QVector<StoredFrame> FrameStore::fetchRecent(int limit)
{
    if(!isOpen()) {
        m_lastError = QStringLiteral("Database not open.");
        return {};
    }

    QVector<StoredFrame> ans;

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    QSqlQuery query(db);

    query.prepare(QStringLiteral(
        "SELECT id, ts, channel, len, payload, hex "
        "FROM frames "
        "ORDER BY id DESC "
        "LIMIT ?"));

    if(limit <= 0) limit = 100;
    query.addBindValue(limit);

    if(!query.exec()) {
        m_lastError = query.lastError().text();
        return {};
    }

    while (query.next()) {
        StoredFrame row;

        row.id = query.value(0).toLongLong();
        row.ts = query.value(1).toString();
        row.channel = query.value(2).toString();
        row.len = (quint16)(query.value(3).toInt());
        row.payload = query.value(4).toByteArray();
        row.hex = query.value(5).toString();

        ans.prepend(row);   // Append reversely
    }

    return ans;
}

bool FrameStore::exportAllFramesToCsv(const QString &filePath)
{
    if(!isOpen()) {
        m_lastError = QStringLiteral("Database not open.");
        return false;
    }

    QFile file(filePath);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_lastError = file.errorString();
        return false;
    }

    file.write("\xEF\xBB\xBF");

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << QStringLiteral("id,ts,channel,len,payload_utf8,hex\n");

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    QSqlQuery query(db);
    if(!query.exec(QStringLiteral(
            "SELECT id, ts, channel, len, payload, hex "
            "FROM frames "
            "ORDER BY id"))) {
        m_lastError = query.lastError().text();
        return false;
    }

    while(query.next()) {
        const QString id = QString::number(query.value(0).toLongLong());
        const QString ts = query.value(1).toString();
        const QString channel = query.value(2).toString();
        const QString len = QString::number(query.value(3).toInt());
        const QString payloadUtf8 = QString::fromUtf8(query.value(4).toByteArray());
        const QString hex = query.value(5).toString();

        out << csvField(id) << QLatin1Char(',')
            << csvField(ts) << QLatin1Char(',')
            << csvField(channel) << QLatin1Char(',')
            << csvField(len) << QLatin1Char(',')
            << csvField(payloadUtf8) << QLatin1Char(',')
            << csvField(hex) << QLatin1Char('\n');
    }

    if(out.status() != QTextStream::Ok) {
        m_lastError = QStringLiteral("Failed while writing CSV.");
        return false;
    }

    out.flush();
    if(!file.flush()) {
        m_lastError = file.errorString();
        return false;
    }

    m_lastError.clear();
    return true;
}

bool FrameStore::ensureSchema()
{
    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    if(!db.isOpen()) {
        m_lastError = QStringLiteral("Database not open.");
        return false;
    }

    QSqlQuery query(db);
    const QString sql = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS frames ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  ts TEXT NOT NULL,"
        "  channel TEXT NOT NULL,"
        "  len INTEGER NOT NULL,"
        "  payload BLOB NOT NULL,"
        "  hex TEXT NOT NULL"
        ")");

    if(!query.exec(sql)) {
        m_lastError = query.lastError().text();
        return false;
    }

    return true;
}