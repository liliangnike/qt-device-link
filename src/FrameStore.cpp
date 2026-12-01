#include <QDir>
#include <QSqlDatabase>
#include <QSqlError>

#include "FrameStore.h"

bool FrameStore::open()
{
    close();

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), kConnectionName);
    if(!db.open()) {
        m_lastError = db.lastError().text();
        QSqlDatabase::removeDatabase(kConnectionName);
        return false;
    }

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