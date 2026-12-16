#include "../src/remotefeed.h"
#include "../src/personalrelay.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QJsonArray>
#include <QTcpSocket>
#include <QEventLoop>
#include <QTimer>
#include <QHostAddress>
#include <QTcpServer>
#include <QDebug>
#define REQUIRE(condition) do { if(!(condition)){qCritical()<<"Failed:"<<#condition<<__LINE__;return 1;} } while(false)
int main(int argc,char** argv){
 QCoreApplication app(argc,argv);
 REQUIRE(personal::validName("PC-DEMO"));REQUIRE(!personal::validName("PC DEMO"));
 REQUIRE(personal::validCode(QString(100000,QChar(65))));REQUIRE(!personal::validCode(QString::fromUtf8("é🟢a")));REQUIRE(personal::validCode(QString::fromUtf8("é🟢a ")));REQUIRE(personal::validCode("0012"));REQUIRE(!personal::validCode("123"));REQUIRE(personal::validCode("12a4"));REQUIRE(personal::validCode("12345"));
 QTemporaryDir tmp;REQUIRE(tmp.isValid());
 auto path=tmp.filePath("synthetic.db");
 auto db=QSqlDatabase::addDatabase("QSQLITE");db.setDatabaseName(path);REQUIRE(db.open());
 QSqlQuery q(db);REQUIRE(q.exec("CREATE TABLE messages(id INTEGER PRIMARY KEY,timestamp TEXT,frequency INTEGER,ric INTEGER,type TEXT,text TEXT,payload_complete INTEGER)"));
 QString longMessage=QString("DEMONSTRATION\n")+QString(3000,QChar('x'))+"\nFIN";
 for(int i=1;i<=120;++i){
  q.prepare("INSERT INTO messages VALUES(?,?,?,?,?,?,?)");
  q.addBindValue(i);q.addBindValue("2026-01-01T10:00:00+01:00");q.addBindValue(169626000);
  q.addBindValue(i==120?22:11);q.addBindValue(i==119?"TONE":"ALPHA");
  q.addBindValue(i==118?QString("partial"):longMessage);q.addBindValue(i!=118);REQUIRE(q.exec());
 }
 q.finish();
 auto page=readRemotePage(path,{11},"","");
 REQUIRE(page.status==200);auto rows=page.body["messages"].toArray();REQUIRE(rows.size()==50);
 REQUIRE(rows.last().toObject()["id"].toString()=="117");REQUIRE(rows.last().toObject()["text"].toString()==longMessage);
 auto older=readRemotePage(path,{11},"",rows.first().toObject()["id"].toString());
 REQUIRE(older.status==200&&older.body["messages"].toArray().size()==50);
 auto forward=readRemotePage(path,{11},"0","");REQUIRE(forward.body["next"].toString()=="50"&&forward.body["more"].toBool());
 REQUIRE(readRemotePage(path,{},"","").status==403);
 REQUIRE(readRemotePage(path,{11},"0 OR 1=1","").status==400);
 REQUIRE(readRemotePage(path,{11},"0","1").status==400);
 QTcpServer reserve;REQUIRE(reserve.listen(QHostAddress::LocalHost,0));auto port=reserve.serverPort();reserve.close();
 RemoteFeed feed;QEventLoop ready;QTimer limit;limit.setSingleShot(true);
 bool listening=false;QObject::connect(&feed,&RemoteFeed::stateChanged,&ready,[&](bool active,QString){listening=active;ready.quit();});
 QObject::connect(&limit,&QTimer::timeout,&ready,&QEventLoop::quit);
 QByteArray key(64,'a');feed.start(path,port,{11},key);limit.start(5000);ready.exec();REQUIRE(listening);
 auto request=[&](QByteArray auth){QTcpSocket socket;socket.connectToHost(QHostAddress::LocalHost,port);if(!socket.waitForConnected(2000))return QByteArray{};socket.write("GET /pocsag/v1/messages HTTP/1.1\r\nHost: localhost\r\nAuthorization: Bearer "+auth+"\r\n\r\n");socket.waitForBytesWritten(1000);QByteArray data;while(socket.state()!=QAbstractSocket::UnconnectedState&&socket.waitForReadyRead(2000))data+=socket.readAll();data+=socket.readAll();return data;};
 REQUIRE(request("wrong").startsWith("HTTP/1.1 401"));
 auto authorized=request(key);REQUIRE(authorized.startsWith("HTTP/1.1 200"));REQUIRE(authorized.contains("DEMONSTRATION"));REQUIRE(!authorized.contains("\"ric\":22"));
 feed.stop();q.prepare("SELECT count(*) FROM messages");REQUIRE(q.exec()&&q.next()&&q.value(0).toInt()==120);
 return 0;
}
