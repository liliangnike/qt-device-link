#include <QDir>
#include <QSqlDatabase>

#include "FrameStore.h"

void FrameStore::close()
{
    if(!QSqlDatabase::contains(kConnectionName)) return;

    QSqlDatabase db = QSqlDatabase::database(kConnectionName);
    if(db.isOpen())
        db.close();

    QSqlDatabase::removeDatabase(kConnectionName);
}