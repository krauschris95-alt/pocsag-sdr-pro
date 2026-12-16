#pragma once
#include <QtCore>
#include <QtNetwork>
#ifdef Q_OS_WIN
#include <windows.h>
#include <bcrypt.h>
#endif

namespace ReleaseCheck {
struct Candidate {
 QString version,tag,file,notes;
 QByteArray sha,signature;
};
inline bool verify(const Candidate& c,const QByteArray& pinned=POCSAG_UPDATE_MODULUS){
#ifdef Q_OS_WIN
 const auto modulus=QByteArray::fromBase64(pinned,QByteArray::Base64UrlEncoding);
 if(modulus.size()!=384||c.signature.size()!=384)return false;
 const QByteArray payload="POCSAG1\n"+c.tag.toUtf8()+"\n"+c.file.toUtf8()+"\n"+c.sha+"\n"+c.notes.toUtf8();
 auto hash=QCryptographicHash::hash(payload,QCryptographicHash::Sha256);
 BCRYPT_RSAKEY_BLOB info{BCRYPT_RSAPUBLIC_MAGIC,3072,3,384,0,0};
 QByteArray blob(reinterpret_cast<const char*>(&info),sizeof(info));
 blob.append("\x01\x00\x01",3);blob+=modulus;
 BCRYPT_ALG_HANDLE alg=nullptr;
 BCRYPT_KEY_HANDLE key=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_RSA_ALGORITHM,nullptr,0)!=0)return false;
 bool ok=false;
 if(BCryptImportKeyPair(alg,nullptr,BCRYPT_RSAPUBLIC_BLOB,&key,
      reinterpret_cast<PUCHAR>(blob.data()),ULONG(blob.size()),0)==0){
  BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
  auto signature=c.signature;
  ok=BCryptVerifySignature(key,&padding,reinterpret_cast<PUCHAR>(hash.data()),32,
      reinterpret_cast<PUCHAR>(signature.data()),ULONG(signature.size()),BCRYPT_PAD_PKCS1)==0;
  BCryptDestroyKey(key);
 }
 BCryptCloseAlgorithmProvider(alg,0);
 return ok;
#else
 Q_UNUSED(c);Q_UNUSED(pinned);return false;
#endif
}
struct Catalogue {
 bool valid=false;
 Candidate latest;
};
inline Catalogue parseCatalogue(const QByteArray& bytes,const QByteArray& pinned=POCSAG_UPDATE_MODULUS){
 const auto doc=QJsonDocument::fromJson(bytes);
 if(!doc.isArray()||doc.array().size()>100)return {};
 Catalogue result{true,{}};
 static const QRegularExpression tagPattern("^v([0-9]{1,6}\\.[0-9]{1,6}\\.[0-9]{1,6})$");
 for(const auto item:doc.array()){
  const auto obj=item.toObject();
  if(obj["draft"].toBool()||obj["prerelease"].toBool())continue;
  const auto tag=obj["tag_name"].toString();
  if(tag.startsWith("mobile-v"))continue;
  const auto match=tagPattern.match(tag);
  const auto assets=obj["assets"].toArray();
  if(!match.hasMatch()||assets.size()!=1)return {};
  const auto version=match.captured(1),file=assets.first().toObject()["name"].toString();
  const auto base="POCSAG-SDR-Pro-"+version+"-windows-x64";
  if(file!=base+"-setup.exe"&&file!=base+".zip")return {};
  auto body=obj["body"].toString().replace("\r\n","\n").trimmed();
  auto line=body.section('\n',-1).split(' ');
  if(body.lastIndexOf('\n')<1||line.size()!=3||line[0]!="POCSAG1"||
     !QRegularExpression("^[a-f0-9]{64}$").match(line[1]).hasMatch())return {};
  Candidate next{version,tag,file,body.left(body.lastIndexOf('\n')).trimmed(),line[1].toLatin1(),
    QByteArray::fromBase64(line[2].toLatin1(),QByteArray::Base64UrlEncoding|QByteArray::AbortOnBase64DecodingErrors)};
  if(!verify(next,pinned))return {};
  if(result.latest.tag.isEmpty()||QVersionNumber::fromString(version)>QVersionNumber::fromString(result.latest.version))result.latest=next;
 }
 return result;
}
inline Catalogue published(){
 QNetworkAccessManager net;
 QNetworkRequest req(QUrl("https://sdr.dnschris.be/pocsag/updates/catalog.json"));
 req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
 req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
 req.setRawHeader("Cache-Control","no-cache");
 req.setTransferTimeout(9000);
 auto reply=net.get(req);
 QTimer timeout;timeout.setSingleShot(true);
 QEventLoop loop;
 QObject::connect(&timeout,&QTimer::timeout,reply,&QNetworkReply::abort);
 QObject::connect(reply,&QNetworkReply::readyRead,reply,[reply]{if(reply->bytesAvailable()>1024*1024)reply->abort();});
 QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
 timeout.start(12000);
 if(!reply->isFinished())loop.exec();
 if(reply->error()!=QNetworkReply::NoError||reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200||reply->bytesAvailable()>1024*1024)return {};
 return parseCatalogue(reply->readAll());
}

// Run on a worker with its own event loop, network manager and bounded file.
inline QString download(Candidate c){
 if(!verify(c))return {};
 const QString folder=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
 if(folder.isEmpty())return {};
 QTemporaryFile output(QDir(folder).filePath("POCSAG-"+c.version+"-XXXXXX.part"));
 if(!output.open())return {};
 QNetworkAccessManager net;
 QUrl url("https://sdr.dnschris.be/pocsag/updates/"+QString::fromLatin1(c.sha)+"/"+c.file);
 for(int hop=0;hop<5;hop++){
  if(url.scheme()!="https"||!url.userInfo().isEmpty()||url.port(443)!=443||
    url.host()!="sdr.dnschris.be")return {};
  QNetworkRequest req(url);
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
  req.setTransferTimeout(15000);
  auto reply=net.get(req);reply->setReadBufferSize(256*1024);
  QEventLoop loop;QTimer deadline;deadline.setSingleShot(true);
  QObject::connect(&deadline,&QTimer::timeout,reply,&QNetworkReply::abort);
  QObject::connect(reply,&QNetworkReply::finished,&loop,&QEventLoop::quit);
  QCryptographicHash sum(QCryptographicHash::Sha256);
  bool failed=false;
  auto drain=[&]{
   while(reply->bytesAvailable()){
    const auto data=reply->read(65536);
    if(data.isEmpty()){failed=true;break;}
    if(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()!=200)continue;
    if(output.size()+data.size()>256LL*1024*1024||output.write(data)!=data.size()){failed=true;break;}
    sum.addData(data);
   }
   if(failed&&!reply->isFinished())reply->abort();
  };
  auto conn=QObject::connect(reply,&QIODevice::readyRead,&loop,drain);
  deadline.start(120000);
  if(!reply->isFinished())loop.exec();
  QObject::disconnect(conn);drain();
  if(failed||reply->error()!=QNetworkReply::NoError)return {};
  const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  if(status>=300&&status<400)return {};
  if(status!=200||sum.result().toHex()!=c.sha||!output.flush())return {};
  output.close();
  const QString finalPath=output.fileName()+(c.file.endsWith(".zip")?".zip":".exe");
  if(!output.rename(finalPath))return {};
  output.setAutoRemove(false);return finalPath;
 }
 return {};
}
}
