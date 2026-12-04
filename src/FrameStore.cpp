#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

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