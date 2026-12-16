#include <limits>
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
 setupConnectionLights();
 auto menu=menuBar()->addMenu("Connexion personnelle");
 menu->addAction("Partager ce PC…",this,&Window::remoteOptions);
 menu->addAction("Se connecter à un PC distant…",this,&Window::remoteClient);
 help->addAction("Rechercher les mises à jour en ligne…",this,&Window::checkOnlineUpdates);
 if(testStorage_)return;
 QTimer::singleShot(0,this,[this]{
  QSettings prefs(settingsFile_,QSettings::IniFormat);if(!prefs.value("personal/auto",false).toBool())return;
  auto stored=loadCredentials(prefs);auto owner=stored["owner"].toString().toLatin1();auto code=stored["code"].toString();auto name=prefs.value("personal/name").toString();
  if(!prefs.value("personal/explicitStreamV3",false).toBool()&&!QRegularExpression("^[0-9]{4}$").match(code).hasMatch())return;
  QSet<int> allowed;if(!personal::validHex(owner)||!personal::validCode(code)||!personal::validName(name))return;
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
  QLineEdit code;code.setEchoMode(QLineEdit::Password);code.setMaxLength((std::numeric_limits<int>::max)());if(personal::validCode(stored["code"].toString()))code.setText(stored["code"].toString());code.setPlaceholderText("4 caractères minimum");form.addRow("Mot de passe personnel",&code);
 auto reveal=new QCheckBox("Afficher le mot de passe");form.addRow(reveal);
 connect(reveal,&QCheckBox::toggled,&dialog,[&](bool on){code.setEchoMode(on?QLineEdit::Normal:QLineEdit::Password);});

 QCheckBox boot("Réactiver ce partage au démarrage (après activation)");boot.setChecked(prefs.value("personal/auto",false).toBool());form.addRow(&boot);
 QLabel state(remoteStatus_);state.setWordWrap(true);form.addRow(&state);
 QComboBox devices;QPushButton disconnectDevice("Déconnecter la session");
  form.addRow("Sessions autorisées",&devices);form.addRow(&disconnectDevice);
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
  QSet<int> allowed;
  auto pc=name.text().trimmed();auto password=code.text();
  if(!personal::validName(pc)||!personal::validCode(password)){QMessageBox::warning(&dialog,"Connexion personnelle","Nom : 3 à 64 caractères (lettres, chiffres, - ou _). Mot de passe de 4 caractères minimum.");return;}
  if(personal::relayOrigin().isEmpty()){QMessageBox::warning(&dialog,"Relais","Relais HTTPS non configuré dans cette compilation.");return;}
  if(QMessageBox::question(&dialog,"Activer le partage personnel","Autorisez-vous la consultation de TOUS les messages lisibles, historique inclus, par les détenteurs du mot de passe via DNSChris ? Les favoris ne limitent pas le partage.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  auto owner=stored["owner"].toString().toLatin1();if(!personal::validHex(owner))owner=personal::randomKey();
  auto saved=saveCredentials(prefs,owner,password);
#ifdef Q_OS_WIN
  if(!saved){QMessageBox::warning(&dialog,"Connexion personnelle","Impossible de protéger les identifiants avec le compte Windows. Partage non modifié.");return;}
#else
  if(!saved&&boot.isChecked()){QMessageBox::warning(&dialog,"Connexion personnelle","Protection permanente indisponible sur cette plateforme.");return;}
#endif
  stored={{"owner",QString::fromLatin1(owner)},{"code",password}};
  prefs.setValue("personal/name",pc);prefs.setValue("personal/explicitStreamV3",true);prefs.setValue("personal/auto",boot.isChecked()&&saved);prefs.sync();
  remoteStatus_="Activation en cours…";state.setText(remoteStatus_);
  remoteFeed_->start(db_.databaseName(),allowed,pc,password,owner);
 });
 connect(&stop,&QPushButton::clicked,&dialog,[&]{remoteFeed_->stop();prefs.setValue("personal/auto",false);prefs.sync();boot.setChecked(false);state.setText("Arrêté");remoteStatus_="Arrêté";});
 QDialogButtonBox buttons(QDialogButtonBox::Close);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
 dialog.exec();
}
#include "releasecheck.h"
namespace {
enum class Light { Offline, Waiting, Online };
void paintState(QLabel* label,Light light,const QString& message){
 const QString key=QString::number(int(light))+message;
 if(label->property("displayKey").toString()==key)return;
 label->setProperty("displayKey",key);
 auto colors=light==Light::Online?"color:#075837;background:#dcf7e9;":light==Light::Offline?"color:#a4141d;background:#ffe5e6;":"color:#904000;background:#ffedcd;";
 label->setStyleSheet(QString("QLabel { %1 border-radius:5px; padding:2px 6px; font-size:12px; font-weight:600; }").arg(colors));
 label->setText("● "+message);
 label->setAccessibleName(message);
}
}
void Window::setupConnectionLights(){
 auto panel=new QWidget(menuBar());
 panel->setObjectName("connectionLights");
 auto row=new QHBoxLayout(panel);row->setContentsMargins(0,0,4,0);row->setSpacing(5);
 auto share=new QLabel(panel);share->setObjectName("personalState");
 auto update=new QLabel(panel);update->setObjectName("publishedState");
 row->addWidget(share);row->addWidget(update);
 menuBar()->setCornerWidget(panel,Qt::TopRightCorner);
 auto lease=new QTimer(panel);lease->setSingleShot(true);
 auto offline=[share]{paintState(share,Light::Offline,"Partage hors ligne");};
 offline();connect(lease,&QTimer::timeout,panel,offline);
 ensureRemoteFeed();
 connect(remoteFeed_.get(),&PersonalRelayHost::connecting,panel,[share,lease]{
  paintState(share,Light::Waiting,"Connexion en cours");lease->start(17000);
 });
 connect(remoteFeed_.get(),&PersonalRelayHost::stateChanged,panel,[share,lease,offline](bool ok,const QString& detail){
  share->setToolTip(detail);
  if(ok){paintState(share,Light::Online,"Partage en ligne");lease->start(17000);}
  else{lease->stop();offline();}
 });
 paintState(update,Light::Waiting,"Vérification en cours");
 auto reserve=[](QLabel* label,const QStringList& samples){
  label->ensurePolished();int width=0;
  for(const auto& text:samples)width=qMax(width,label->fontMetrics().horizontalAdvance("● "+text));
  label->setFixedWidth(width+20);label->setAlignment(Qt::AlignCenter);
 };
 reserve(share,{"Partage en ligne","Partage hors ligne","Connexion en cours"});
 reserve(update,{"Vérification en cours","Aucune mise à jour publiée","Serveur indisponible","Version publiée 999.999.999"});
 panel->setFixedWidth(share->width()+update->width()+9);

 if(testStorage_&&!QCoreApplication::arguments().contains("--isolated-profile"))return;
 auto refresh=new QTimer(panel);refresh->setSingleShot(true);
 auto watcher=new QFutureWatcher<ReleaseCheck::Catalogue>(panel);
 connect(watcher,&QFutureWatcher<ReleaseCheck::Catalogue>::finished,panel,[watcher,update,refresh]{
  const auto result=watcher->result();
  if(!result.valid)paintState(update,Light::Waiting,"Serveur indisponible");
  else if(result.latest.tag.isEmpty())paintState(update,Light::Offline,"Aucune mise à jour publiée");
  else paintState(update,Light::Online,"Version publiée "+result.latest.version);
  refresh->start(result.valid?60000:15000);
 });
 connect(refresh,&QTimer::timeout,panel,[watcher]{
  watcher->setFuture(QtConcurrent::run([]{return ReleaseCheck::published();}));
 });
 refresh->start(0);
}

void Window::checkOnlineUpdates(){
 auto probe=new QFutureWatcher<ReleaseCheck::Catalogue>(this);
 connect(probe,&QFutureWatcher<ReleaseCheck::Catalogue>::finished,this,[this,probe]{
  const auto result=probe->result();probe->deleteLater();
  if(!result.valid){QMessageBox::warning(this,"Mises à jour","Serveur indisponible ou signature invalide. Aucun téléchargement.");return;}
  const auto candidate=result.latest;
  const auto current=QVersionNumber::fromString(QString::fromLatin1(POCSAG_BUILD_VERSION));
  if(candidate.tag.isEmpty()||QVersionNumber::fromString(candidate.version)<=current){
   QMessageBox::information(this,"Mises à jour","Version actuelle : "+current.toString()+"\nAucune nouvelle version officielle.");return;
  }
  QMessageBox info(QMessageBox::Question,"Mise à jour vérifiée",QString(),QMessageBox::Yes|QMessageBox::No,this);
  info.setTextFormat(Qt::PlainText);info.setDefaultButton(QMessageBox::No);
  info.setText("Version actuelle : "+current.toString()+"\nDisponible : "+candidate.version+"\n\n"+candidate.notes+"\n\nTélécharger le fichier vérifié ?");
  if(info.exec()!=QMessageBox::Yes)return;
  auto watcher=new QFutureWatcher<QString>(this);
  connect(watcher,&QFutureWatcher<QString>::finished,this,[this,watcher]{
   const QString file=watcher->result();watcher->deleteLater();
   if(file.isEmpty()){QMessageBox::warning(this,"Mises à jour","Échec du téléchargement ou du contrôle de signature.");return;}
   if(file.endsWith(".zip")){QMessageBox::information(this,"Archive vérifiée","Extraire dans un nouveau dossier et conserver les données existantes.\n"+file);return;}
   if(QMessageBox::question(this,"Installation","Fichier vérifié : "+file+"\nLancer l’installateur ? La réception peut être interrompue.",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
    QDesktopServices::openUrl(QUrl::fromLocalFile(file));
  });
  watcher->setFuture(QtConcurrent::run([candidate]{return ReleaseCheck::download(candidate);}));
 });
 probe->setFuture(QtConcurrent::run([]{return ReleaseCheck::published();}));
}

void Window::remoteClient(){
 // A separate read-only window; never starts, tunes or reconfigures a local SDR.
 auto dialog=new QDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowTitle("POCSAG SDR Pro — Client personnel distant");dialog->resize(850,600);
 auto layout=new QVBoxLayout(dialog);auto form=new QFormLayout;layout->addLayout(form);
 auto name=new QLineEdit;name->setPlaceholderText("Nom choisi sur le PC hôte");name->setMaxLength(64);form->addRow("Nom du PC",name);
 auto key=new QLineEdit;key->setEchoMode(QLineEdit::Password);key->setMaxLength((std::numeric_limits<int>::max)());form->addRow("Mot de passe personnel",key);
 auto remember=new QCheckBox("Mémoriser la connexion sur ce PC");remember->setChecked(true);form->addRow(remember);
 {QSettings prefs(settingsFile_,QSettings::IniFormat);name->setText(prefs.value("personalClient/name").toString());auto saved=QString::fromUtf8(protectKey(prefs.value("personalClient/protectedCode").toByteArray(),false));if(personal::validCode(saved))key->setText(saved);}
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
   auto req=personal::request(session->endpoint,"/pocsag/v3/login");req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
   auto reply=manager->post(req,QJsonDocument(QJsonObject{{"name",session->name},{"pin",session->code},{"platform","Windows"}}).toJson(QJsonDocument::Compact));session->busy=true;auto generation=session->generation;
   connect(reply,&QNetworkReply::finished,dialog,[=]{
    auto statusCode=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(4097);auto error=reply->error();reply->deleteLater();
    if(generation!=session->generation)return;
    session->busy=false;
    if(statusCode==403||statusCode==429){session->active=false;timer->stop();status->setText(statusCode==429?"Trop de tentatives. Réessayez plus tard.":"Nom ou mot de passe incorrect");return;}
    if(statusCode!=200||error!=QNetworkReply::NoError||bytes.size()>4096){status->setText("PC ou relais hors ligne — nouvelle tentative automatique");return;}
    auto data=QJsonDocument::fromJson(bytes).object();auto id=data["id"].toString().toLatin1(),secret=data["token"].toString().toLatin1();
    if(!personal::validHex(id)||!personal::validHex(secret)){status->setText("Réponse du relais invalide");return;}
    session->id=id;session->token=secret;status->setText("Session ouverte");
   });
   return;
  }
  if(history&&(session->rows.isEmpty()||session->olderDone||session->rows.size()>=1000)){status->setText("Aucune autre page disponible dans cette consultation.");return;}
  auto endpoint=session->endpoint;endpoint.setPath("/pocsag/v3/"+QString::fromLatin1(session->id)+"/messages");
  QUrlQuery query;if(history)query.addQueryItem("before",QString::number(session->rows.firstKey()));else if(!session->next.isEmpty())query.addQueryItem("after",session->next);endpoint.setQuery(query);
  QNetworkRequest request(endpoint);request.setRawHeader("X-Pocsag-Session",session->device);request.setRawHeader("X-Pocsag-Platform","Windows");request.setRawHeader("Authorization","Bearer "+session->token);request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);request.setTransferTimeout(15000);
  auto reply=manager->get(request);session->busy=true;auto generation=session->generation;
  connect(reply,&QNetworkReply::finished,dialog,[=]{
   const auto state=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(4*1024*1024+1);auto error=reply->error();reply->deleteLater();
   if(generation!=session->generation)return;session->busy=false;
   if(error!=QNetworkReply::NoError||state!=200||bytes.size()>4*1024*1024){
    if(state==401){session->id.clear();session->token.clear();status->setText("Reconnexion…");}
    else if(state==403){session->rows.clear();session->next.clear();session->active=false;timer->stop();render();status->setText("Session révoquée");}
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
   status->setText("Connecté : "+session->name+" | "+QString::number(session->rows.size())+" messages en consultation");if(!page.isEmpty())render();
  });
 };
 connect(timer,&QTimer::timeout,dialog,[=]{poll(false);});
 auto prefFile=settingsFile_;
 connect(filter,&QLineEdit::textChanged,dialog,[=]{QSettings prefs(prefFile,QSettings::IniFormat);prefs.setValue("remoteClient/favorites",filter->text());render();});
 connect(start,&QPushButton::clicked,dialog,[=]{
  auto address=personal::relayOrigin();auto pc=name->text().trimmed();auto password=key->text();
  if(address.isEmpty()||!personal::validName(pc)||!personal::validCode(password)){
   status->setText(address.isEmpty()?"Relais HTTPS non configuré":"Nom du PC valide et mot de passe de 4 caractères minimum requis");return;}
  {QSettings prefs(prefFile,QSettings::IniFormat);if(remember->isChecked()){auto protectedCode=protectKey(password.toUtf8(),true);if(!protectedCode.isEmpty()){prefs.setValue("personalClient/name",pc);prefs.setValue("personalClient/protectedCode",protectedCode);}}else{prefs.remove("personalClient/name");prefs.remove("personalClient/protectedCode");}}
  ++session->generation;session->device=personal::randomKey();session->endpoint=address;session->name=pc;session->code=password;session->id.clear();session->token.clear();session->rows.clear();session->next.clear();session->busy=false;session->olderDone=false;session->active=true;render();status->setText("Connexion…");timer->start();poll(false);
 });
 connect(stop,&QPushButton::clicked,dialog,[=]{timer->stop();++session->generation;session->token.clear();session->id.clear();session->code.clear();session->busy=false;session->active=false;session->rows.clear();session->next.clear();key->clear();render();status->setText("Non connecté");});
 connect(older,&QPushButton::clicked,dialog,[=]{poll(true);});
 dialog->show();
}
