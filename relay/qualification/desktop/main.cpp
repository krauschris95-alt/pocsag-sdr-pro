#define NOMINMAX
#include "releasecheck.h"
#include "remotefeed.h"
#include <QtSql>
#include <QtConcurrent>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 if(argc==2){
  QFile f(argv[1]);if(!f.open(QIODevice::ReadOnly))return 2;
  auto o=QJsonDocument::fromJson(f.readAll()).array().first().toObject();
  auto tag=o["tag_name"].toString(),file=o["assets"].toArray().first().toObject()["name"].toString(),body=o["body"].toString();
  auto parts=body.section('\n',-1).split(' ');
  ReleaseCheck::Candidate c{tag.mid(1),tag,file,body.left(body.lastIndexOf('\n')).trimmed(),parts[1].toLatin1(),QByteArray::fromBase64(parts[2].toLatin1(),QByteArray::Base64UrlEncoding)};
  if(!ReleaseCheck::verify(c))return 3;
  c.notes+="X";if(ReleaseCheck::verify(c))return 4;
  QTextStream(stdout)<<"OK signature and tamper rejection"<<file<<Qt::endl;return 0;
 }
 auto path=QDir(QDir::tempPath()).filePath(QUuid::createUuid().toString()+".db");
 auto db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(path);
 if(!db.open())return 5;QSqlQuery q(db);
 if(!q.exec("PRAGMA journal_mode=WAL")||!q.exec("CREATE TABLE messages(id INTEGER PRIMARY KEY,timestamp TEXT,frequency INTEGER,ric INTEGER,type TEXT,text TEXT,payload_complete INTEGER)"))return 6;
 if(!q.exec("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<50000) INSERT INTO messages SELECT i,'2026-01-01T10:00:00Z',169625000,42+i%2,'ALPHA',printf('%01024d',i),1 FROM n"))return 7;
 if(!q.exec("PRAGMA wal_checkpoint(PASSIVE)"))return 10;q.finish();
 QTimer timer;timer.setTimerType(Qt::PreciseTimer);QElapsedTimer clock;clock.start();qint64 last=0,gap=0;int ticks=0;
 QObject::connect(&timer,&QTimer::timeout,[&]{
  auto now=clock.elapsed();gap=qMax(gap,now-last);last=now;ticks++;
  if(!q.exec("INSERT INTO messages(timestamp,frequency,ric,type,text,payload_complete) VALUES ('2026-01-01',169625000,42,'ALPHA','live',1)"))app.exit(9);
 });timer.start(10);
 QFutureWatcher<bool> watcher;
 QObject::connect(&watcher,&QFutureWatcher<bool>::finished,[&]{
  QTextStream(stdout)<<"500 pages, 50k rows, elapsed ms "<<clock.elapsed()<<", writes "<<ticks<<", max tick gap ms "<<gap<<Qt::endl;
  app.exit(watcher.result()&&ticks>0?0:8);
 });
 watcher.setFuture(QtConcurrent::run([=]{
  for(int i=0;i<500;i++){
   auto page=readRemotePage(path,{},QString::number(1+i*50),{},true);
   if(page.status!=200||page.body["messages"].toArray().size()!=50)return false;
  }return true;
 }));return app.exec();
}