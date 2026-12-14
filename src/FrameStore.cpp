#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QDateTime>

#include "FrameStore.h"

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