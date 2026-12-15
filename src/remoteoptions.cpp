#include "window.h"
#include "remotefeed.h"
#include <QtWidgets>
#include <QRandomGenerator>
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
#include <QSslSocket>

namespace {
QByteArray personalToken(){
 QByteArray bytes(32,0);auto random=QRandomGenerator::system();
 for(int i=0;i<32;i+=4){auto word=random->generate();for(int j=0;j<4;++j)bytes[i+j]=char(word>>(j*8));}
 return bytes.toHex();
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
void Window::setupRemoteMenu(QMenu* help){
 auto menu=menuBar()->addMenu("Connexion personnelle");
 menu->addAction("Serveur distant Android / PC…",this,&Window::remoteOptions);
 menu->addAction("Lire un serveur personnel distant…",this,&Window::remoteClient);
 help->addAction("Rechercher les mises à jour en ligne…",this,&Window::checkOnlineUpdates);
}
void Window::remoteOptions(){
 if(!remoteFeed_)remoteFeed_=std::make_unique<RemoteFeed>();
 QDialog dialog(this);dialog.setWindowTitle("Connexion personnelle");dialog.resize(560,380);
 QFormLayout form(&dialog);
 QLabel info("Service privé, désactivé au démarrage. Le PC n'expose aucun port réseau public. Utiliser un proxy HTTPS personnel pour connecter les appareils autorisés.");
 info.setWordWrap(true);form.addRow(&info);
 QSettings prefs(settingsFile_,QSettings::IniFormat);
 QSpinBox port;port.setRange(1024,65535);port.setValue(prefs.value("remote/port",18765).toInt());form.addRow("Port local", &port);
 QPlainTextEdit scope;scope.setPlaceholderText("Capcodes que vous êtes autorisé à partager, séparés par des espaces");scope.setPlainText(prefs.value("remote/authorizedCapcodes").toString());form.addRow("Périmètre autorisé",&scope);
 QLineEdit token;token.setReadOnly(true);token.setEchoMode(QLineEdit::Password);token.setText(QString::fromLatin1(remoteToken_));form.addRow("Clé personnelle (session)",&token);
 QPushButton copy("Copier la clé personnelle");form.addRow(&copy);
 connect(&copy,&QPushButton::clicked,&dialog,[&]{if(!remoteToken_.isEmpty())QApplication::clipboard()->setText(QString::fromLatin1(remoteToken_));});
 QLabel state(remoteStatus_);state.setWordWrap(true);form.addRow(&state);
 QPushButton start("Activer / renouveler la clé"),stop("Désactiver immédiatement");
 form.addRow(&start);form.addRow(&stop);
 connect(remoteFeed_.get(),&RemoteFeed::stateChanged,&dialog,[&](bool enabled,QString value){Q_UNUSED(enabled);state.setText(value);token.setText(QString::fromLatin1(remoteToken_));});
 connect(&start,&QPushButton::clicked,&dialog,[&]{
  QSet<int> allowed;if(!parseScope(scope.toPlainText(),allowed)){QMessageBox::warning(&dialog,"Capcodes","Indiquer de 1 à 128 capcodes numériques autorisés (0–2097151).");return;}
  if(QMessageBox::question(&dialog,"Activer le partage personnel","Confirmez-vous que vous êtes autorisé à partager le texte complet des capcodes saisis avec les détenteurs de cette clé ?")!=QMessageBox::Yes)return;
  remoteFeed_->stop();remoteToken_=personalToken();token.setText(QString::fromLatin1(remoteToken_));
  prefs.setValue("remote/port",port.value());prefs.setValue("remote/authorizedCapcodes",scope.toPlainText());
  // Server access is unrelated to the selected/favorite capcodes in the Windows UI.
  remoteStatus_="Activation en cours…";state.setText(remoteStatus_);
  remoteFeed_->start(db_.databaseName(),quint16(port.value()),allowed,remoteToken_);
 });
 connect(&stop,&QPushButton::clicked,&dialog,[&]{remoteFeed_->stop();remoteToken_.clear();token.clear();state.setText("Arrêté");remoteStatus_="Arrêté";});
 QDialogButtonBox buttons(QDialogButtonBox::Close);form.addRow(&buttons);connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
 // Persistent status even when dialog is closed (one connection per server instance).
 if(!remoteStatusConnected_){connect(remoteFeed_.get(),&RemoteFeed::stateChanged,this,[this](bool ok,QString value){remoteStatus_=value;if(!ok)remoteToken_.clear();});remoteStatusConnected_=true;}
 dialog.exec();
}
void Window::checkOnlineUpdates(){
 static const QString prefix="https://github.com/krauschris95-alt/pocsag-sdr-pro/releases/tag/";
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
  QVersionNumber current(0,1,19),best=current;QString bestTag;bool preview=false;
  static const QRegularExpression tagPattern("^v([0-9]+\\.[0-9]+\\.[0-9]+)$");
  for(auto item:doc.array()){
   auto obj=item.toObject();if(obj["draft"].toBool())continue;
   auto tag=obj["tag_name"].toString();auto match=tagPattern.match(tag);if(!match.hasMatch())continue;
   auto version=QVersionNumber::fromString(match.captured(1));if(QVersionNumber::compare(version,best)<=0)continue;
   bool installer=false;for(auto a:obj["assets"].toArray()){auto name=a.toObject()["name"].toString();if(name=="POCSAG-SDR-Pro-"+match.captured(1)+"-windows-x64-setup.exe")installer=true;}
   if(!installer)continue;
   best=version;bestTag=tag;preview=obj["prerelease"].toBool();
  }
  if(bestTag.isEmpty()){QMessageBox::information(this,"Mises à jour","Aucune version Windows plus récente trouvée.");return;}
  if(QMessageBox::question(this,"Mise à jour disponible","Version "+best.toString()+(preview?" (préversion)":"")+" disponible. Ouvrir la publication officielle pour télécharger le programme d'installation ? Aucun arrêt ni remplacement automatique.")==QMessageBox::Yes)QDesktopServices::openUrl(QUrl(prefix+bestTag));
 });
}

void Window::remoteClient(){
 // A separate read-only window; never starts, tunes or reconfigures a local SDR.
 auto dialog=new QDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowTitle("POCSAG SDR Pro — Client personnel distant");dialog->resize(850,600);
 auto layout=new QVBoxLayout(dialog);auto form=new QFormLayout;layout->addLayout(form);
 auto url=new QLineEdit;url->setPlaceholderText("https://serveur-personnel");form->addRow("Adresse HTTPS",url);
 auto key=new QLineEdit;key->setEchoMode(QLineEdit::Password);form->addRow("Clé personnelle",key);
 auto filter=new QLineEdit;filter->setPlaceholderText("Capcodes favoris numériques, séparés par des espaces");form->addRow("Mes capcodes (locaux)",filter);
 auto buttons=new QHBoxLayout;layout->addLayout(buttons);
 auto start=new QPushButton("Connecter");auto stop=new QPushButton("Déconnecter");auto older=new QPushButton("Charger des messages précédents");
 buttons->addWidget(start);buttons->addWidget(stop);buttons->addWidget(older);auto status=new QLabel("Non connecté");layout->addWidget(status);
 auto tabs=new QTabWidget;auto all=new QPlainTextEdit;auto selected=new QPlainTextEdit;all->setReadOnly(true);selected->setReadOnly(true);tabs->addTab(all,"Toute la Belgique — messages lisibles");tabs->addTab(selected,"Mes capcodes");layout->addWidget(tabs,1);
 auto timer=new QTimer(dialog);timer->setInterval(2000);auto manager=new QNetworkAccessManager(dialog);
 struct Session {QUrl endpoint;QByteArray token;QMap<qint64,QJsonObject> rows;QString next;bool active=false,busy=false,olderDone=false;quint64 generation=0;};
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
  if(history&&(session->rows.isEmpty()||session->olderDone||session->rows.size()>=1000)){status->setText("Aucune autre page disponible dans cette consultation.");return;}
  auto endpoint=session->endpoint;endpoint.setPath("/pocsag/v1/messages");
  QUrlQuery query;if(history)query.addQueryItem("before",QString::number(session->rows.firstKey()));else if(!session->next.isEmpty())query.addQueryItem("after",session->next);endpoint.setQuery(query);
  QNetworkRequest request(endpoint);request.setRawHeader("Authorization","Bearer "+session->token);request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);request.setTransferTimeout(10000);
  auto reply=manager->get(request);session->busy=true;auto generation=session->generation;
  connect(reply,&QNetworkReply::finished,dialog,[=]{
   const auto state=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();auto bytes=reply->read(4*1024*1024+1);auto error=reply->error();reply->deleteLater();
   if(generation!=session->generation)return;session->busy=false;
   if(error!=QNetworkReply::NoError||state!=200||bytes.size()>4*1024*1024){
    if(state==401||state==403){session->rows.clear();session->next.clear();render();status->setText("Accès refusé — vérifier la clé personnelle");}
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
   status->setText("Connecté : "+session->endpoint.host()+" | "+QString::number(session->rows.size())+" messages en consultation");render();
  });
 };
 connect(timer,&QTimer::timeout,dialog,[=]{poll(false);});
 connect(filter,&QLineEdit::textChanged,dialog,[=]{render();});
 connect(start,&QPushButton::clicked,dialog,[=]{
  auto address=QUrl(url->text().trimmed(),QUrl::StrictMode);
  if(!address.isValid()||address.scheme()!="https"||address.host().isEmpty()||!address.userInfo().isEmpty()||address.hasQuery()||address.hasFragment()||(!address.path().isEmpty()&&address.path()!="/")||!QRegularExpression("^[0-9a-f]{64}$").match(key->text().trimmed()).hasMatch()){
   status->setText("Adresse HTTPS personnelle et clé de 64 caractères requises");return;}
  ++session->generation;session->endpoint=address;session->token=key->text().trimmed().toLatin1();session->rows.clear();session->next.clear();session->busy=false;session->olderDone=false;session->active=true;render();status->setText("Connexion…");timer->start();poll(false);
 });
 connect(stop,&QPushButton::clicked,dialog,[=]{timer->stop();++session->generation;session->token.clear();session->busy=false;session->active=false;session->rows.clear();session->next.clear();key->clear();render();status->setText("Non connecté");});
 connect(older,&QPushButton::clicked,dialog,[=]{poll(true);});
 dialog->show();
}
