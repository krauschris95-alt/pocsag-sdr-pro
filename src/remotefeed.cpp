#include "remotefeed.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <QUuid>
#include <QVariant>
#include <algorithm>
#include <memory>

namespace {
constexpr int PageSize=50, HeaderLimit=8192, ClientLimit=12, BodyLimit=4*1024*1024;
bool cursor(const QString& s,qint64& n) {
 if(s.isEmpty())return true;
 static const QRegularExpression digits("^[0-9]{1,19}$");
 bool ok=false;n=s.toLongLong(&ok);
 return ok&&digits.match(s).hasMatch()&&n>=0;
}
RemoteFeedPage error(int status,QString message){return {status,{{"error",message}}};}
bool equalToken(const QByteArray& a,const QByteArray& b){
 if(a.size()!=b.size())return false;
 unsigned int diff=0;for(qsizetype i=0;i<a.size();++i)diff|=static_cast<unsigned char>(a[i]^b[i]);return diff==0;
}
void respond(QTcpSocket* socket,RemoteFeedPage page){
 auto body=QJsonDocument(page.body).toJson(QJsonDocument::Compact);
 if(body.size()>BodyLimit){page=error(413,"Page trop volumineuse ; aucun message tronqué.");body=QJsonDocument(page.body).toJson(QJsonDocument::Compact);}
 QByteArray status=page.status==200?"OK":page.status==401?"Unauthorized":page.status==404?"Not Found":page.status==503?"Service Unavailable":"Bad Request";
 socket->write("HTTP/1.1 "+QByteArray::number(page.status)+" "+status+"\r\nContent-Type: application/json; charset=utf-8\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\nContent-Length: "+QByteArray::number(body.size())+"\r\n\r\n"+body);
 socket->disconnectFromHost();
}
}
RemoteFeedPage readRemotePage(const QString& database,const QSet<int>& allowed,const QString& after,const QString& before,bool fullStream){
 qint64 a=0,b=0;
 if(!cursor(after,a)||!cursor(before,b)||(!after.isEmpty()&&!before.isEmpty())||(!before.isEmpty()&&b==0))return error(400,"Curseur invalide");
 if((allowed.isEmpty()&&!fullStream)||allowed.size()>128)return error(403,"Aucun périmètre autorisé");
 for(int ric:allowed)if(ric<0||ric>2097151)return error(403,"Périmètre invalide");
 auto name="remote-read-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
 auto result=error(503,"Lecture temporairement indisponible");
 {
  auto db=QSqlDatabase::addDatabase("QSQLITE",name);
  db.setDatabaseName(database);db.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=50");
  if(db.open()){
   QSqlQuery q(db);q.setForwardOnly(true);
   QStringList marks;for(int ric:allowed){Q_UNUSED(ric);marks<<"?";}
   const bool forward=!after.isEmpty();
   QString statement="SELECT id,timestamp,frequency,ric,type,text FROM messages WHERE ";
   if(!allowed.isEmpty())statement+="ric IN ("+marks.join(',')+") AND ";
   statement+="type IN ('ALPHA','NUMERIC') AND payload_complete=1 AND length(trim(text))>0";
   if(forward)statement+=" AND id>?";else if(!before.isEmpty())statement+=" AND id<?";
   statement+=forward?" ORDER BY id ASC LIMIT 51":" ORDER BY id DESC LIMIT 51";
   if(q.prepare(statement)){
    for(int ric:allowed)q.addBindValue(ric);
    if(forward)q.addBindValue(a);else if(!before.isEmpty())q.addBindValue(b);
    if(q.exec()){
     QJsonArray rows;QList<QJsonObject> batch;bool more=false;
     qsizetype bytes=0;
     while(q.next()){
      if(batch.size()>=PageSize){more=true;break;}
      QJsonObject row{{"id",q.value(0).toString()},{"timestamp",q.value(1).toString()},{"frequency",q.value(2).toDouble()},{"ric",q.value(3).toInt()},{"type",q.value(4).toString()},{"text",q.value(5).toString()}};
      auto size=QJsonDocument(row).toJson(QJsonDocument::Compact).size()+1;
      if(size>BodyLimit-1024&&batch.isEmpty()){result=error(413,"Message trop volumineux ; aucun texte tronqué");break;}
      if(bytes+size>BodyLimit-1024){more=true;break;}
      bytes+=size;batch.append(row);
     }
     if(!q.lastError().isValid()&&result.status!=413){
      if(!forward)std::reverse(batch.begin(),batch.end());
      for(const auto& row:batch)rows.append(row);
      auto next=batch.isEmpty()?QString::number(a):batch.last()["id"].toString();
      auto oldest=batch.isEmpty()?QString{}:batch.first()["id"].toString();
      result={200,{{"schema",1},{"messages",rows},{"next",next},{"oldest",oldest},{"more",more}}};
     }
    }
   }
   q.finish();db.close();
  }
 }
 QSqlDatabase::removeDatabase(name);return result;
}
RemoteFeed::RemoteFeed(QObject* parent):QObject(parent){}
RemoteFeed::~RemoteFeed(){stop();}
void RemoteFeed::start(QString database,quint16 port,QSet<int> allowed,QByteArray token){
 stop();
 if(allowed.isEmpty()||allowed.size()>128||token.size()!=64||port==0){emit stateChanged(false,"Paramètres incomplets");return;}
 thread_=new QThread;worker_=new QObject;worker_->moveToThread(thread_);
 auto worker=worker_;auto generation=++generation_;
 connect(thread_,&QThread::finished,worker,&QObject::deleteLater);
 connect(thread_,&QThread::started,worker,[this,worker,database,port,allowed,token,generation]{
  auto server=new QTcpServer(worker);server->setMaxPendingConnections(ClientLimit);
  auto sockets=std::make_shared<QSet<QTcpSocket*>>();
  connect(server,&QTcpServer::newConnection,worker,[server,sockets,database,allowed,token]{
   while(server->hasPendingConnections()){
    auto socket=server->nextPendingConnection();
    if(sockets->size()>=ClientLimit){socket->abort();socket->deleteLater();continue;}
    sockets->insert(socket);
    socket->setReadBufferSize(HeaderLimit+1);
    auto timeout=new QTimer(socket);timeout->setSingleShot(true);
    QObject::connect(timeout,&QTimer::timeout,socket,[socket]{socket->abort();});
    timeout->start(10000);
    QObject::connect(socket,&QTcpSocket::disconnected,socket,[socket,sockets]{sockets->remove(socket);socket->deleteLater();});
    QObject::connect(socket,&QTcpSocket::readyRead,socket,[socket,database,allowed,token]{
     if(socket->property("answered").toBool()){socket->readAll();return;}
     auto bytes=socket->peek(HeaderLimit+1);
     if(bytes.size()>HeaderLimit){socket->abort();return;}
     auto end=bytes.indexOf("\r\n\r\n");if(end<0)return;
     socket->setProperty("answered",true);
     socket->readAll();
     auto lines=bytes.left(end).split('\n');if(lines.isEmpty()){respond(socket,error(400,"Requête invalide"));return;}
     auto request=lines.takeFirst().trimmed().split(' ');
     QByteArray auth;bool duplicate=false,body=false;int count=0;
     for(auto line:lines){auto sep=line.indexOf(':');if(sep<1){duplicate=true;break;}auto key=line.left(sep).trimmed().toLower();auto value=line.mid(sep+1).trimmed();
      if(key=="authorization"){++count;auth=value;}
      if(key=="transfer-encoding"||(key=="content-length"&&value!="0"))body=true;
     }
     if(duplicate||body||request.size()!=3||request[0]!="GET"||!request[2].startsWith("HTTP/1.")||!request[1].startsWith('/')){respond(socket,error(400,"Requête invalide"));return;}
     if(count!=1||!equalToken(auth,"Bearer "+token)){respond(socket,error(401,"Autorisation requise"));return;}
     auto url=QUrl::fromEncoded(request[1],QUrl::StrictMode);
     if(!url.isValid()||!url.host().isEmpty()||url.path()!="/pocsag/v1/messages"){respond(socket,error(404,"Route inconnue"));return;}
     QUrlQuery query(url);auto items=query.queryItems();if(items.size()>1||(items.size()==1&&items[0].first!="after"&&items[0].first!="before")){respond(socket,error(400,"Paramètre invalide"));return;}
     respond(socket,readRemotePage(database,allowed,query.queryItemValue("after"),query.queryItemValue("before")));
    });
   }
  });
  const bool ok=server->listen(QHostAddress::LocalHost,port);
  auto status=ok?QString("Actif : 127.0.0.1:%1 (proxy HTTPS privé requis)").arg(port):QString("Impossible d'ouvrir le port local.");
  QMetaObject::invokeMethod(this,[this,generation,ok,status]{if(generation==generation_)emit stateChanged(ok,status);},Qt::QueuedConnection);
 });
 thread_->start();
}
void RemoteFeed::stop(){
 ++generation_;if(!thread_)return;
 // No receive/UI thread work on requests. The worker owns listener and SQL reads.
 thread_->quit();thread_->wait();delete thread_;thread_=nullptr;worker_=nullptr;
 emit stateChanged(false,"Arrêté");
}
