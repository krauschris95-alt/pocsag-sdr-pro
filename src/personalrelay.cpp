#include "personalrelay.h"
#include "remotefeed.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QRandomGenerator>
#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QDateTime>
#include <memory>
namespace personal {
QUrl relayOrigin(){
 QString configured=QString::fromLatin1(POCSAG_RELAY_ORIGIN);
 if(configured.isEmpty()){
  QFile f(QDir(QCoreApplication::applicationDirPath()).filePath("pocsag-relay.json"));
  if(f.open(QIODevice::ReadOnly)&&f.size()<4096)configured=QJsonDocument::fromJson(f.readAll()).object()["origin"].toString();
 }
 const QUrl u(configured,QUrl::StrictMode);
 if(!u.isValid()||u.scheme()!="https"||u.host().isEmpty()||!u.userInfo().isEmpty()||u.hasQuery()||u.hasFragment()||(!u.path().isEmpty()&&u.path()!="/"))return {};
 return u;
}
bool validName(const QString& name){return QRegularExpression("^[A-Za-z0-9][A-Za-z0-9_-]{2,63}$").match(name).hasMatch();}
bool validCode(const QString& code){return QRegularExpression("^[ -~]{12,128}$").match(code).hasMatch()&&!code.trimmed().isEmpty();}
bool validHex(const QByteArray& value){return QRegularExpression("^[0-9a-f]{64}$").match(QString::fromLatin1(value)).hasMatch();}
QByteArray randomKey(){QByteArray bytes(32,0);auto random=QRandomGenerator::system();for(int i=0;i<32;i+=4){auto word=random->generate();for(int j=0;j<4;++j)bytes[i+j]=char(word>>(j*8));}return bytes.toHex();}
QByteArray hash(const QByteArray& key){return QCryptographicHash::hash(key,QCryptographicHash::Sha256).toHex();}
QByteArray derive(const QString& code,const QByteArray& id){
 if(!validCode(code)||!validHex(id))return {};
 return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256,code.toUtf8(),"POCSAG-Remote-v2:"+id,600000,32).toHex();
}
QNetworkRequest request(const QUrl& origin,const QString& path,const QByteArray& key){
 auto url=origin;url.setPath(path);url.setQuery(QString{});
 QNetworkRequest req(url);req.setRawHeader("Accept","application/json");
 if(!key.isEmpty())req.setRawHeader("Authorization","Bearer "+key);
 req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
 req.setTransferTimeout(15000);return req;
}
}
PersonalRelayHost::PersonalRelayHost(QObject* parent):QObject(parent){}
PersonalRelayHost::~PersonalRelayHost(){stop();}
void PersonalRelayHost::start(QString database,QSet<int> allowed,QString name,QString code,QByteArray owner){
 stop();auto origin=personal::relayOrigin();
 if(origin.isEmpty()||!personal::validName(name)||!personal::validCode(code)||!personal::validHex(owner)||allowed.isEmpty()||allowed.size()>128){
  emit stateChanged(false,origin.isEmpty()?"Relais personnel non configuré dans cette compilation":"Paramètres incomplets");return;
 }
 origin_=origin;owner_=owner;generation_=personal::randomKey();
 auto generation=generation_;auto revision=++revision_;lastEpoch_=qMax(lastEpoch_+1,QDateTime::currentMSecsSinceEpoch());auto startedAt=lastEpoch_;
 thread_=new QThread;auto worker=new QObject;worker->moveToThread(thread_);
 connect(thread_,&QThread::finished,worker,&QObject::deleteLater);
 connect(thread_,&QThread::started,worker,[this,worker,origin,owner,generation,revision,startedAt,database,allowed,name,code=std::move(code)]()mutable{
  auto id=personal::hash(owner);auto access=personal::derive(code,id);code.fill(QChar());auto readHash=personal::hash(access);access.fill(0);
  auto manager=new QNetworkAccessManager(worker);auto timer=new QTimer(worker);timer->setSingleShot(true);
  auto answer=std::make_shared<QJsonObject>();
  auto notify=[this,revision](bool active,QString text){QMetaObject::invokeMethod(this,[this,revision,active,text]{if(revision==revision_)emit stateChanged(active,text);},Qt::QueuedConnection);};
  auto pending=std::make_shared<QSet<QString>>();
  connect(this,&PersonalRelayHost::disconnectReader,worker,[pending](const QString& id){
   if(personal::validHex(id.toLatin1())&&pending->size()<32)pending->insert(id);
  });
  auto poll=[=]{
   auto req=personal::request(origin,"/pocsag/v2/"+QString::fromLatin1(id)+"/host",owner);
   req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
   QJsonObject data{{"name",name},{"readHash",QString::fromLatin1(readHash)},{"generation",QString::fromLatin1(generation)},{"startedAt",double(startedAt)}};
   QJsonArray revoke;
   for(const auto& key:*pending)revoke.append(key);
   data["disconnect"]=revoke;
   if(!answer->isEmpty())data["answer"]=*answer;
   auto reply=manager->post(req,QJsonDocument(data).toJson(QJsonDocument::Compact));
   QObject::connect(reply,&QNetworkReply::finished,worker,[=]{
    const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(65537);auto error=reply->error();reply->deleteLater();
    if(error!=QNetworkReply::NoError||status!=200||bytes.size()>65536){
     notify(false,status==409?"Nom du PC déjà utilisé":status==404?"Route POCSAG absente sur le relais":"Relais POCSAG indisponible — nouvelle tentative");
     timer->start(2000);return;
    }
    QJsonParseError parse;auto body=QJsonDocument::fromJson(bytes,&parse).object();
    if(parse.error!=QJsonParseError::NoError||!body.contains("job")){notify(false,"Réponse du relais POCSAG invalide");timer->start(2000);return;}
    QMap<QString,QString> devices;
    for(const auto& item:body["devices"].toArray()){
     const auto entry=item.toObject();const auto key=entry["id"].toString();
     if(!personal::validHex(key.toLatin1())||devices.size()>=32)continue;
     devices.insert(key,entry["platform"].toString()=="Android"?"Android":"Windows");
    }
    for(const auto& key:revoke)if(!devices.contains(key.toString()))pending->remove(key.toString());
    QMetaObject::invokeMethod(this,[this,revision,devices]{
     if(revision==revision_&&devices_!=devices){devices_=devices;emit devicesChanged();}
    },Qt::QueuedConnection);
    *answer=QJsonObject{};
    auto job=body["job"].toObject();if(!job.isEmpty()){
     auto jobId=job["id"].toString();
     if(QRegularExpression("^[0-9a-f]{32}$").match(jobId).hasMatch()){
      auto page=readRemotePage(database,allowed,job["after"].toString(),job["before"].toString());
      *answer={{"id",jobId},{"status",page.status},{"body",page.body}};
     }
    }
    notify(true,"En ligne : "+name);timer->start(answer->isEmpty()?700:1);
   });
  };
  QObject::connect(timer,&QTimer::timeout,worker,poll);
  timer->start(1);
 });
 thread_->start();
}
void PersonalRelayHost::stop(){
 ++revision_;
 if(!devices_.isEmpty()){devices_.clear();emit devicesChanged();}
 if(thread_){
  thread_->quit();thread_->wait();delete thread_;thread_=nullptr;
  // Best-effort authenticated withdrawal. A generation prevents an old stop
  // request from closing a new registration. A crashed/offline host expires.
  if(!origin_.isEmpty()&&personal::validHex(owner_)&&personal::validHex(generation_)){
   auto manager=new QNetworkAccessManager(this);
   auto req=personal::request(origin_,"/pocsag/v2/"+QString::fromLatin1(personal::hash(owner_))+"/stop",owner_);
   req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
   auto reply=manager->post(req,QJsonDocument(QJsonObject{{"generation",QString::fromLatin1(generation_)}}).toJson(QJsonDocument::Compact));
   connect(reply,&QNetworkReply::finished,manager,&QObject::deleteLater);
  }
  owner_.fill(0);owner_.clear();generation_.clear();emit stateChanged(false,"Arrêté");
 }
}
