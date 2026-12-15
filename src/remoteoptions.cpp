#include "window.h"
#include "personalrelay.h"
#include <QtWidgets>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <QSysInfo>
#include <QSettings>
#include <QDesktopServices>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QVersionNumber>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QMap>
#include <memory>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincrypt.h>
#endif
#include <QSslSocket>

namespace {
// Protect the permanent access key with the Windows user account, as in the
// existing personal SDR access. Never save unencrypted credentials.
QByteArray protectKey(QByteArray input,bool encrypt){
#ifdef Q_OS_WIN
 if(input.isEmpty())return {};
 DATA_BLOB in{DWORD(input.size()),reinterpret_cast<BYTE*>(input.data())},out{};
 BOOL ok=encrypt?CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out):
                 CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out);
 if(!ok)return {};
 QByteArray result(reinterpret_cast<char*>(out.pbData),out.cbData);LocalFree(out.pbData);return result;
#else
 Q_UNUSED(input);Q_UNUSED(encrypt);return {};
#endif
}
QJsonObject loadCredentials(QSettings& prefs){
 return QJsonDocument::fromJson(protectKey(prefs.value("personal/protectedCredentials").toByteArray(),false)).object();
}
bool saveCredentials(QSettings& prefs,const QByteArray& owner,const QString& code){
 auto raw=QJsonDocument(QJsonObject{{"owner",QString::fromLatin1(owner)},{"code",code}}).toJson(QJsonDocument::Compact);
 auto cipher=protectKey(raw,true);raw.fill(0);if(cipher.isEmpty())return false;
 prefs.setValue("personal/protectedCredentials",cipher);prefs.sync();return prefs.status()==QSettings::NoError;
}
bool parseScope(QString text,QSet<int>& codes){
 static const QRegularExpression digits("^[0-9]{1,7}$");
 for(auto item:text.split(QRegularExpression("[,;\\s]+"),Qt::SkipEmptyParts)){
  bool ok=false;int n=item.toInt(&ok);
  if(!ok||!digits.match(item).hasMatch()||n<0||n>2097151)return false;
  codes.insert(n);
 }
 return !codes.isEmpty()&&codes.size()<=128;
}
}
void Window::ensureRemoteFeed(){
 if(remoteFeed_)return;
 remoteFeed_=std::make_unique<PersonalRelayHost>();
 connect(remoteFeed_.get(),&PersonalRelayHost::stateChanged,this,[this](bool ok,QString value){Q_UNUSED(ok);remoteStatus_=value;});
}
void Window::setupRemoteMenu(QMenu* help){
 auto menu=menuBar()->addMenu("Connexion personnelle");
 menu->addAction("Partager ce PC…",this,&Window::remoteOptions);
 menu->addAction("Se connecter à un PC distant…",this,&Window::remoteClient);
 help->addAction("Rechercher les mises à jour en ligne…",this,&Window::checkOnlineUpdates);
 if(testStorage_)return;
 QTimer::singleShot(0,this,[this]{
  QSettings prefs(settingsFile_,QSettings::IniFormat);if(!prefs.value("personal/auto",false).toBool())return;
  auto stored=loadCredentials(prefs);auto owner=stored["owner"].toString().toLatin1();auto code=stored["code"].toString();auto name=prefs.value("personal/name").toString();
  QSet<int> allowed;if(!personal::validHex(owner)||!personal::validCode(code)||!personal::validName(name)||!parseScope(prefs.value("personal/authorizedCapcodes").toString(),allowed))return;
  ensureRemoteFeed();remoteFeed_->start(db_.databaseName(),allowed,name,code,owner);
 });
}
void Window::remoteOptions(){
 ensureRemoteFeed();
 QDialog dialog(this);dialog.setWindowTitle("Partager ce PC — Connexion personnelle");dialog.resize(560,400);
 QFormLayout form(&dialog);
 QLabel info("Le relais HTTPS commun est préconfiguré. Les appareils autorisés saisissent uniquement le nom de ce PC et le mot de passe choisi. Aucun port entrant sur ce PC.");
 info.setWordWrap(true);form.addRow(&info);
 QSettings prefs(settingsFile_,QSettings::IniFormat);auto stored=loadCredentials(prefs);
 QLineEdit name(prefs.value("personal/name",QSysInfo::machineHostName()).toString());name.setMaxLength(64);form.addRow("Nom unique du PC",&name);
 QLineEdit code(stored["code"].toString());code.setEchoMode(QLineEdit::Password);code.setMaxLength(128);code.setPlaceholderText("Mot de passe personnel (12 caractères ou plus)");form.addRow("Mot de passe personnel",&code);
 auto reveal=new QCheckBox("Afficher le mot de passe");form.addRow(reveal);
 connect(reveal,&QCheckBox::toggled,&dialog,[&](bool on){code.setEchoMode(on?QLineEdit::Normal:QLineEdit::Password);});
 QPlainTextEdit scope;scope.setPlaceholderText("Capcodes que vous êtes autorisé à partager, séparés par des espaces");scope.setPlainText(prefs.value("personal/authorizedCapcodes").toString());form.addRow("Périmètre autorisé",&scope);
 QCheckBox boot("Réactiver ce partage au démarrage (après activation)");boot.setChecked(prefs.value("personal/auto",false).toBool());form.addRow(&boot);
 QLabel state(remoteStatus_);state.setWordWrap(true);form.addRow(&state);
 QComboBox devices;QPushButton disconnectDevice("Déconnecter la session");
 form.addRow("Appareils actifs (45 s)",&devices);form.addRow(&disconnectDevice);
 auto refreshDevices=[&]{
  const auto current=devices.currentData();devices.clear();
  const auto list=remoteFeed_->devices();
  for(auto it=list.cbegin();it!=list.cend();++it)devices.addItem(it.value()+" · "+it.key().left(10),it.key());
  const int index=devices.findData(current);if(index>=0)devices.setCurrentIndex(index);
  disconnectDevice.setEnabled(!list.isEmpty());
 };
 refreshDevices();
 connect(remoteFeed_.get(),&PersonalRelayHost::devicesChanged,&dialog,refreshDevices);
 connect(&disconnectDevice,&QPushButton::clicked,&dialog,[&]{
  const QString key=devices.currentData().toString();
  if(key.isEmpty())return;
  if(QMessageBox::question(&dialog,"Déconnecter",devices.currentText()+" sera déconnecté. Pour interdire une nouvelle connexion, changez le mot de passe. Continuer ?")==QMessageBox::Yes)
   emit remoteFeed_->disconnectReader(key);
 });
 QPushButton start("Activer / appliquer le partage"),stop("Désactiver immédiatement");
 form.addRow(&start);form.addRow(&stop);
 connect(remoteFeed_.get(),&PersonalRelayHost::stateChanged,&dialog,[&](bool active,QString value){Q_UNUSED(active);state.setText(value);});
 connect(&start,&QPushButton::clicked,&dialog,[&]{
  QSet<int> allowed;if(!parseScope(scope.toPlainText(),allowed)){QMessageBox::warning(&dialog,"Capcodes","Indiquer de 1 à 128 capcodes numériques autorisés (0–2097151).");return;}
  auto pc=name.text().trimmed();auto password=code.text();
  if(!personal::validName(pc)||!personal::validCode(password)){QMessageBox::warning(&dialog,"Connexion personnelle","Nom : 3 à 64 caractères (lettres, chiffres, - ou _). Mot de passe : 12 à 128 caractères ASCII.");return;}
  if(personal::relayOrigin().isEmpty()){QMessageBox::warning(&dialog,"Relais","Relais HTTPS non configuré dans cette compilation.");return;}
  if(QMessageBox::question(&dialog,"Activer le partage personnel","Confirmez-vous que vous êtes autorisé à partager les messages complets des capcodes saisis aux détenteurs de ce mot de passe ?")!=QMessageBox::Yes)return;
  auto owner=stored["owner"].toString().toLatin1();if(!personal::validHex(owner))owner=personal::randomKey();
  auto saved=saveCredentials(prefs,owner,password);
#ifdef Q_OS_WIN
  if(!saved){QMessageBox::warning(&dialog,"Connexion personnelle","Impossible de protéger les identifiants avec le compte Windows. Partage non modifié.");return;}
#else
  if(!saved&&boot.isChecked()){QMessageBox::warning(&dialog,"Connexion personnelle","Protection permanente indisponible sur cette plateforme.");return;}
#endif
  stored={{"owner",QString::fromLatin1(owner)},{"code",password}};
  prefs.setValue("personal/name",pc);prefs.setValue("personal/authorizedCapcodes",scope.toPlainText());prefs.setValue("personal/auto",boot.isChecked()&&saved);prefs.sync();
  remoteStatus_="Activation en cours…";state.setText(remoteStatus_);
  remoteFeed_->start(db_.databaseName(),allowed,pc,password,owner);
 });
 connect(&stop,&QPushButton::clicked,&dialog,[&]{remoteFeed_->stop();prefs.setValue("personal/auto",false);prefs.sync();boot.setChecked(false);state.setText("Arrêté");remoteStatus_="Arrêté";});
 QDialogButtonBox buttons(QDialogButtonBox::Close);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
 dialog.exec();
}
#include "releasecheck.h"
void Window::checkOnlineUpdates(){

 auto manager=new QNetworkAccessManager(this);
 QNetworkRequest req(QUrl("https://api.github.com/repos/krauschris95-alt/pocsag-sdr-pro/releases?per_page=30"));
 req.setRawHeader("Accept","application/vnd.github+json");req.setRawHeader("User-Agent","POCSAG-SDR-Pro");
 req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
 req.setTransferTimeout(15000);
 auto reply=manager->get(req);
 connect(reply,&QNetworkReply::finished,this,[this,reply,manager]{
  const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
  auto bytes=reply->read(1024*1024+1);auto error=reply->error();reply->deleteLater();manager->deleteLater();
  if(error!=QNetworkReply::NoError||status!=200||bytes.size()>1024*1024){
   QMessageBox::warning(this,"Mises à jour","Vérification en ligne indisponible. Aucune modification effectuée.");return;
  }
  QJsonParseError parse;auto doc=QJsonDocument::fromJson(bytes,&parse);
  if(parse.error!=QJsonParseError::NoError||!doc.isArray()){QMessageBox::warning(this,"Mises à jour","Réponse de mise à jour invalide.");return;}
  QVersionNumber current=QVersionNumber::fromString(QString::fromLatin1(POCSAG_BUILD_VERSION)),best=current;ReleaseCheck::Candidate candidate;bool unsignedBuild=false;
  static const QRegularExpression tagPattern("^v([0-9]+\\.[0-9]+\\.[0-9]+)$");
  for(auto item:doc.array()){
   auto obj=item.toObject();if(obj["draft"].toBool())continue;
   auto publisher=obj["author"].toObject()["login"].toString();if(publisher!="krauschris95-alt"||obj["prerelease"].toBool())continue;
   auto tag=obj["tag_name"].toString();auto match=tagPattern.match(tag);if(!match.hasMatch())continue;
   auto version=QVersionNumber::fromString(match.captured(1));if(QVersionNumber::compare(version,best)<=0)continue;
   bool installer=false;for(auto a:obj["assets"].toArray()){auto name=a.toObject()["name"].toString();if(name=="POCSAG-SDR-Pro-"+match.captured(1)+"-windows-x64-setup.exe")installer=true;}
   if(!installer)continue;
   auto body=obj["body"].toString().replace("\r\n","\n").trimmed();
   auto line=body.section('\n',-1).split(' ');
   if(line.size()!=3||line[0]!="POCSAG1"||line[1].size()!=64){unsignedBuild=true;continue;}
   ReleaseCheck::Candidate next{match.captured(1),tag,"POCSAG-SDR-Pro-"+match.captured(1)+"-windows-x64-setup.exe",
     body.left(body.lastIndexOf('\n')).trimmed(),line[1].toLatin1(),
     QByteArray::fromBase64(line[2].toLatin1(),QByteArray::Base64UrlEncoding)};
   if(!ReleaseCheck::verify(next)){unsignedBuild=true;continue;}
   best=version;candidate=next;
  }
  if(candidate.tag.isEmpty()){
   QMessageBox::information(this,"Mises à jour","Version actuelle : "+current.toString()+
     (unsignedBuild?"\nSignature non vérifiable. Aucun téléchargement.":"\nAucune nouvelle version officielle."));return;
  }
  QMessageBox info(QMessageBox::Question,"Mise à jour vérifiée",QString(),QMessageBox::Yes|QMessageBox::No,this);
  info.setTextFormat(Qt::PlainText);info.setDefaultButton(QMessageBox::No);
  info.setText("Version actuelle : "+current.toString()+"\nDisponible : "+candidate.version+"\n\n"+candidate.notes+"\n\nTélécharger le programme d’installation ?");
  if(info.exec()!=QMessageBox::Yes)return;
  auto watcher=new QFutureWatcher<QString>(this);
  connect(watcher,&QFutureWatcher<QString>::finished,this,[this,watcher]{
   const QString file=watcher->result();watcher->deleteLater();
   if(file.isEmpty()){QMessageBox::warning(this,"Mises à jour","Échec du téléchargement ou du contrôle de signature.");return;}
   if(QMessageBox::question(this,"Installation","Fichier vérifié : "+file+"\nLancer l’installateur ? La réception peut être interrompue.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
    QDesktopServices::openUrl(QUrl::fromLocalFile(file));
  });
  watcher->setFuture(QtConcurrent::run([candidate]{return ReleaseCheck::download(candidate);}));
 });
}

void Window::remoteClient(){
 // A separate read-only window; never starts, tunes or reconfigures a local SDR.
 auto dialog=new QDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowTitle("POCSAG SDR Pro — Client personnel distant");dialog->resize(850,600);
 auto layout=new QVBoxLayout(dialog);auto form=new QFormLayout;layout->addLayout(form);
 auto name=new QLineEdit;name->setPlaceholderText("Nom choisi sur le PC hôte");name->setMaxLength(64);form->addRow("Nom du PC",name);
 auto key=new QLineEdit;key->setEchoMode(QLineEdit::Password);key->setMaxLength(128);form->addRow("Mot de passe personnel",key);
 auto remember=new QCheckBox("Mémoriser la connexion sur ce PC");remember->setChecked(true);form->addRow(remember);
 {QSettings prefs(settingsFile_,QSettings::IniFormat);name->setText(prefs.value("personalClient/name").toString());key->setText(QString::fromUtf8(protectKey(prefs.value("personalClient/protectedCode").toByteArray(),false)));}
 auto filter=new QLineEdit;filter->setPlaceholderText("Capcodes favoris numériques, séparés par des espaces");form->addRow("Mes capcodes (locaux)",filter);
 {QSettings prefs(settingsFile_,QSettings::IniFormat);filter->setText(prefs.value("remoteClient/favorites").toString());}
 auto buttons=new QHBoxLayout;layout->addLayout(buttons);
 auto start=new QPushButton("Connecter");auto stop=new QPushButton("Déconnecter");auto older=new QPushButton("Charger des messages précédents");
 buttons->addWidget(start);buttons->addWidget(stop);buttons->addWidget(older);auto status=new QLabel("Non connecté");layout->addWidget(status);
 auto tabs=new QTabWidget;auto all=new QPlainTextEdit;auto selected=new QPlainTextEdit;all->setReadOnly(true);selected->setReadOnly(true);tabs->addTab(all,"Toute la Belgique — messages lisibles");tabs->addTab(selected,"Mes capcodes");layout->addWidget(tabs,1);
 auto timer=new QTimer(dialog);timer->setInterval(2000);auto manager=new QNetworkAccessManager(dialog);
 struct Session {QUrl endpoint;QString name,code;QByteArray id,token,device;QMap<qint64,QJsonObject> rows;QString next;bool active=false,busy=false,olderDone=false;quint64 generation=0;};
 auto session=std::make_shared<Session>();
 auto render=[=]{
  QStringList entire,favorites;QSet<int> allowed;parseScope(filter->text(),allowed);
  for(auto it=session->rows.constEnd();it!=session->rows.constBegin();){--it;const auto& m=it.value();auto ric=m["ric"].toInt(-1);
   auto text=m["timestamp"].toString()+"  |  "+QString("%1").arg(ric,7,10,QChar('0'))+"\n"+m["text"].toString()+"\n";
   entire<<text;if(allowed.contains(ric))favorites<<text;
  }
  auto update=[](QPlainTextEdit* view,const QStringList& records){auto bar=view->verticalScrollBar();auto prior=bar->value();view->setPlainText(records.join("\n"));bar->setValue(prior);};
  update(all,entire);update(selected,favorites);
 };
 auto poll=[=](bool history){
  if(!session->active||session->busy)return;
  if(session->id.isEmpty()){
   if(history)return;
   auto req=personal::request(session->endpoint,"/pocsag/v2/lookup");auto address=req.url();QUrlQuery query;query.addQueryItem("name",session->name.toLower());address.setQuery(query);req.setUrl(address);
   auto reply=manager->get(req);session->busy=true;auto generation=session->generation;
   connect(reply,&QNetworkReply::finished,dialog,[=]{
    auto statusCode=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(4097);auto error=reply->error();reply->deleteLater();
    if(generation!=session->generation)return;
    if(statusCode!=200||error!=QNetworkReply::NoError||bytes.size()>4096){session->busy=false;status->setText(statusCode==404?"PC hors ligne ou nom inconnu":"Relais HTTPS indisponible");return;}
    auto id=QJsonDocument::fromJson(bytes).object()["id"].toString().toLatin1();
    if(!personal::validHex(id)){session->busy=false;status->setText("Réponse du relais invalide");return;}
    auto watcher=new QFutureWatcher<QByteArray>(dialog);auto code=session->code;
    connect(watcher,&QFutureWatcher<QByteArray>::finished,dialog,[=]{
     auto derived=watcher->result();watcher->deleteLater();if(generation!=session->generation)return;
     session->busy=false;if(!personal::validHex(derived)){status->setText("Code personnel invalide");session->active=false;timer->stop();return;}
     session->id=id;session->token=derived;status->setText("Vérification du mot de passe…");
    });
    watcher->setFuture(QtConcurrent::run([code,id]{return personal::derive(code,id);}));
   });
   return;
  }
  if(history&&(session->rows.isEmpty()||session->olderDone||session->rows.size()>=1000)){status->setText("Aucune autre page disponible dans cette consultation.");return;}
  auto endpoint=session->endpoint;endpoint.setPath("/pocsag/v2/"+QString::fromLatin1(session->id)+"/messages");
  QUrlQuery query;if(history)query.addQueryItem("before",QString::number(session->rows.firstKey()));else if(!session->next.isEmpty())query.addQueryItem("after",session->next);endpoint.setQuery(query);
  QNetworkRequest request(endpoint);request.setRawHeader("X-Pocsag-Session",session->device);request.setRawHeader("X-Pocsag-Platform","Windows");request.setRawHeader("Authorization","Bearer "+session->token);request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);request.setTransferTimeout(15000);
  auto reply=manager->get(request);session->busy=true;auto generation=session->generation;
  connect(reply,&QNetworkReply::finished,dialog,[=]{
   const auto state=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(4*1024*1024+1);auto error=reply->error();reply->deleteLater();
   if(generation!=session->generation)return;session->busy=false;
   if(error!=QNetworkReply::NoError||state!=200||bytes.size()>4*1024*1024){
    if(state==401||state==403||state==429){session->rows.clear();session->next.clear();session->active=false;timer->stop();render();status->setText("Accès refusé — vérifier le nom et le mot de passe");}
    else status->setText("Déconnecté — nouvelle tentative automatique");
    return;
   }
   QJsonParseError parse;auto body=QJsonDocument::fromJson(bytes,&parse).object();auto list=body["messages"].toArray();
   if(parse.error!=QJsonParseError::NoError||body["schema"].toInt()!=1||!body["messages"].isArray()||list.size()>50){status->setText("Protocole incompatible");return;}
   QMap<qint64,QJsonObject> page;qint64 previous=0;
   for(auto item:list){auto m=item.toObject();bool ok=false;auto id=m["id"].toString().toLongLong(&ok);
    if(!ok||id<=previous||!m["text"].isString()||m["ric"].toInt(-1)<0){status->setText("Page invalide");return;}
    previous=id;page.insert(id,m);
   }
   auto next=body["next"].toString();bool ok=false;auto cursor=next.toLongLong(&ok);
   if(!ok||cursor<0||(previous&&cursor!=previous)){status->setText("Curseur invalide");return;}
   if(!history)session->next=next;else session->olderDone=!body["more"].toBool();
   for(auto it=page.begin();it!=page.end();++it)session->rows.insert(it.key(),it.value());
   while(session->rows.size()>1000)session->rows.erase(session->rows.begin());
   status->setText("Connecté : "+session->name+" | "+QString::number(session->rows.size())+" messages en consultation");render();
  });
 };
 connect(timer,&QTimer::timeout,dialog,[=]{poll(false);});
 auto prefFile=settingsFile_;
 connect(filter,&QLineEdit::textChanged,dialog,[=]{QSettings prefs(prefFile,QSettings::IniFormat);prefs.setValue("remoteClient/favorites",filter->text());render();});
 connect(start,&QPushButton::clicked,dialog,[=]{
  auto address=personal::relayOrigin();auto pc=name->text().trimmed();auto password=key->text();
  if(address.isEmpty()||!personal::validName(pc)||!personal::validCode(password)){
   status->setText(address.isEmpty()?"Relais HTTPS non configuré":"Nom du PC valide et mot de passe de 12 caractères minimum requis");return;}
  {QSettings prefs(prefFile,QSettings::IniFormat);if(remember->isChecked()){auto protectedCode=protectKey(password.toUtf8(),true);if(!protectedCode.isEmpty()){prefs.setValue("personalClient/name",pc);prefs.setValue("personalClient/protectedCode",protectedCode);}}else{prefs.remove("personalClient/name");prefs.remove("personalClient/protectedCode");}}
  ++session->generation;session->device=personal::randomKey();session->endpoint=address;session->name=pc;session->code=password;session->id.clear();session->token.clear();session->rows.clear();session->next.clear();session->busy=false;session->olderDone=false;session->active=true;render();status->setText("Connexion…");timer->start();poll(false);
 });
 connect(stop,&QPushButton::clicked,dialog,[=]{timer->stop();++session->generation;session->token.clear();session->id.clear();session->code.clear();session->busy=false;session->active=false;session->rows.clear();session->next.clear();key->clear();render();status->setText("Non connecté");});
 connect(older,&QPushButton::clicked,dialog,[=]{poll(true);});
 dialog->show();
}
