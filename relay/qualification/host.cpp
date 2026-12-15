#include "personalrelay.h"
#include <QtCore>
#include <QtNetwork>
#include <QtSql>
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 auto ssl=QSslConfiguration::defaultConfiguration();
 ssl.setCaCertificates(QSslCertificate::fromPath("test.crt"));
 QSslConfiguration::setDefaultConfiguration(ssl);
 QTemporaryDir dir;
 if(!dir.isValid())return 2;
 auto db=QSqlDatabase::addDatabase("QSQLITE");
 db.setDatabaseName(dir.filePath("synthetic.db"));
 if(!db.open())return 3;
 QSqlQuery q(db);
 if(!q.exec("PRAGMA journal_mode=WAL"))return 4;
 if(!q.exec("CREATE TABLE messages(id INTEGER PRIMARY KEY,timestamp TEXT,frequency INTEGER,ric INTEGER,type TEXT,text TEXT,payload_complete INTEGER)"))return 5;
 auto write=[&](int ric,QString text,int complete){
  q.prepare("INSERT INTO messages(timestamp,frequency,ric,type,text,payload_complete) VALUES('2026-01-01T10:00:00Z',169625000,?,'ALPHA',?,?)");
  q.addBindValue(ric);q.addBindValue(text);q.addBindValue(complete);
  return q.exec();
 };
 for(int i=1;i<=55;i++)if(!write(42,QString::number(i),1))return 6;
 if(!write(43,"EXCLU",1)||!write(42,"INCOMPLET",0))return 7;
 PersonalRelayHost host;
 QObject::connect(&host,&PersonalRelayHost::stateChanged,&app,[](bool ok,QString state){
  if(ok){QFile ready("ready");ready.open(QIODevice::WriteOnly);}
  else qWarning()<<state;
 });
 host.start(db.databaseName(),{42},"PC-SYNTH","synthetic-pass-123",personal::randomKey());
 QTimer check;
 bool sent=false,revoked=false;
 QObject::connect(&check,&QTimer::timeout,&app,[&]{
  if(!sent&&QFile::exists("send")){
   sent=true;
   if(!write(42,QString("Été 🟢\n").repeated(5000)+"FIN",1))app.exit(8);
  }
  if(!revoked&&QFile::exists("revoke")&&!host.devices().isEmpty()){
   revoked=true;emit host.disconnectReader(host.devices().firstKey());
  }
  if(QFile::exists("done"))app.exit(sent&&revoked?0:9);
 });
 check.start(50);
 QTimer::singleShot(90000,&app,[&]{app.exit(10);});
 return app.exec();
}
