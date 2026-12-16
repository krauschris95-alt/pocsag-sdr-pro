#include "personalrelay.h"
#include "window.h"
#include "presentationwidgets.h"
#include <QtWidgets>
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QSettings>
#include <QStandardPaths>
#include <QSaveFile>
#include <QTimeZone>
#include <cmath>
#include <numbers>
#include <set>
#include "soapyradio.h"
#include "nativeradio.h"
#include "radiocatalog.h"
#include "messagemodel.h"
#include "messageinspection.h"
#include <QSqlError>
#include "datastore.h"
void Window::sql(const QString& text){QSqlQuery q(db_);if(!q.exec(text))throw std::runtime_error(q.lastError().text().toStdString());}
void Window::paintEvent(QPaintEvent* event){
 QMainWindow::paintEvent(event);
 static const QPixmap source=[]{
  if(QFile::exists(":/art/alerte112.png"))return QPixmap(":/art/alerte112.png");
  const auto file=QCoreApplication::applicationDirPath()+"/alerte112.png";
  return QFile::exists(file)?QPixmap(file):QPixmap{};
 }();
 if(source.isNull() || size().isEmpty())return;
 // Scale once in window coordinates. Transparent children share the same pixels.
 if(windowArt.size()!=size() || artLight!=glacier_){
  artLight=glacier_;
  windowArt=QPixmap(size());
  windowArt.fill(glacier_?QColor("#ffffff"):QColor("#0b1e33"));
  QPainter cache(&windowArt);
  cache.setRenderHint(QPainter::SmoothPixmapTransform);
  const QSize scaled=source.size().scaled(size(),Qt::KeepAspectRatioByExpanding);
  const QRect target((width()-scaled.width())/2,(height()-scaled.height())*2/5,
                     scaled.width(),scaled.height());
  cache.setOpacity(glacier_?0.16:0.19);
  cache.drawPixmap(target,source);
 }
 QPainter painter(this);
 painter.drawPixmap(event->rect(),windowArt,event->rect());
}

class MessageTable final:public QTableView{
protected:
 void scrollContentsBy(int dx,int dy)override{
  QTableView::scrollContentsBy(dx,dy);
  viewport()->update(); // The watermark is fixed to the window, not the rows.
 }
 void paintEvent(QPaintEvent* event)override{
  auto messages=static_cast<MessageModel*>(model());
  QScopedValueRollback<bool> painting(messages->painting,true);

  QTableView::paintEvent(event);
  if(messages->reportPaint&&messages->oldestPainted){
   const auto elapsed=QDateTime::currentMSecsSinceEpoch()-messages->oldestPainted;
   messages->oldestPainted=0;
   messages->reportPaint(elapsed);
  }
 }
};
static QTableView* table(QSqlQueryModel* model){auto t=new MessageTable;
 QPointer<QTableView> view=t;
 static_cast<MessageModel*>(model)->onPageReady=[view]{if(view)view->viewport()->update();};t->setModel(model);t->setSelectionBehavior(QAbstractItemView::SelectRows);t->setSelectionMode(QAbstractItemView::ExtendedSelection);t->setAlternatingRowColors(true);t->verticalHeader()->hide();t->verticalHeader()->setDefaultSectionSize(22);t->horizontalHeader()->setStretchLastSection(true);t->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);t->setSortingEnabled(true);t->setWordWrap(false);t->setTextElideMode(Qt::ElideRight);t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);t->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);t->setFont(QFont("Consolas",10));return t;}
Window::Window(QString storageDirectory,std::unique_ptr<SpeechBackend> speechBackend,bool asyncHistory):speech_(std::move(speechBackend)){
 diagnosticPool_.setMaxThreadCount(1);preferencePool_.setMaxThreadCount(1);
 setWindowTitle("POCSAG SDR Pro — 0.1.22");resize(1440,980);
 auto original=storageDirectory.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation):storageDirectory;bootstrapFile_=QDir(original).filePath("storage-location.json");auto dir=storageDirectory.isEmpty()?resolveDataStore(original):storageDirectory;QDir().mkpath(dir);
 settingsFile_=dir+"/preferences.ini";testStorage_=!storageDirectory.isEmpty();asyncHistory_=asyncHistory||!testStorage_;
 RadioCatalog::configureRuntime(settingsFile_);
 db_=QSqlDatabase::addDatabase("QSQLITE");db_.setDatabaseName(dir+"/pocsag.db");if(!db_.open())throw std::runtime_error(db_.lastError().text().toStdString());
 backupBeforeSchemaUpgrade(db_);
 sql("PRAGMA journal_mode=WAL");sql("PRAGMA busy_timeout=50");
 sql("CREATE TABLE IF NOT EXISTS messages(id INTEGER PRIMARY KEY, timestamp TEXT, frequency INTEGER, baud INTEGER, ric INTEGER, function INTEGER, type TEXT, text TEXT, corrected INTEGER, receiver TEXT)");
 sql("CREATE INDEX IF NOT EXISTS messages_ric ON messages(ric)");
 sql("CREATE TABLE IF NOT EXISTS capcodes(ric INTEGER PRIMARY KEY CHECK(ric BETWEEN 0 AND 2097151),alias TEXT,color TEXT DEFAULT '#47d7ff',active INTEGER DEFAULT 1,show_bottom INTEGER DEFAULT 1,path TEXT DEFAULT '',description TEXT DEFAULT '')");
 sql("CREATE TABLE IF NOT EXISTS profiles(name TEXT PRIMARY KEY,path TEXT,capcodes TEXT DEFAULT '',enabled INTEGER DEFAULT 0)");
 sql("CREATE TABLE IF NOT EXISTS journal_outbox(id INTEGER PRIMARY KEY,message_id INTEGER,path TEXT,line BLOB,done INTEGER DEFAULT 0)");
 sql("CREATE INDEX IF NOT EXISTS outbox_pending ON journal_outbox(done,id)");
 migrate();
 sql("CREATE TABLE IF NOT EXISTS flex_messages(id INTEGER PRIMARY KEY AUTOINCREMENT,timestamp TEXT NOT NULL,frequency INTEGER NOT NULL,address TEXT NOT NULL,baud INTEGER NOT NULL,levels INTEGER NOT NULL,type TEXT NOT NULL,text TEXT NOT NULL,receiver TEXT NOT NULL)");
 sql("CREATE INDEX IF NOT EXISTS flex_messages_time ON flex_messages(id)");
 flexModel_=new QSqlQueryModel(this);
 all_=new MessageModel;all_->setParent(this);saved_=new MessageModel;saved_->setParent(this);static_cast<MessageModel*>(all_)->problem=[this](QString error){technical("Lecture tableau : "+error);if(refreshTimer_)refreshTimer_->start(500);};static_cast<MessageModel*>(saved_)->problem=[this](QString error){technical("Lecture capcodes : "+error);if(refreshTimer_)refreshTimer_->start(500);};
 if(qEnvironmentVariableIsSet("POCSAG_MEASURE_PAINT")){
  static_cast<MessageModel*>(all_)->reportPaint=[this](qint64 ms){
   technical(QString("live_paint_ms=%1").arg(ms));
  };
 }
 auto central=new QWidget;auto layout=new QVBoxLayout(central);setCentralWidget(central);layout->setContentsMargins(8,0,8,0);layout->setSpacing(0);
 auto toolbar=addToolBar("Réception");toolbar->setMovable(false);
 auto add=[&](QString title,auto fn){auto a=toolbar->addAction(title);connect(a,&QAction::triggered,this,fn);return a;};
 auto startAction=add("▶ Démarrer le SDR principal",[this]{start();});auto stopAction=add("■ Arrêter tous les SDR",[this]{receiveWanted_=false;stopReceivers();updateSdrIndicator();status_->setText("Réception arrêtée");});
 auto settingsAction=add("Paramètres de réception…",[this]{receiverOptions();});settingsAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
 auto openAction=add("Ouvrir IQ…",[this]{auto f=QFileDialog::getOpenFileName(this,"Ouvrir IQ CU8 (I/Q non signé 8 bits)",{},"IQ (*.cu8 *.bin);;Tous (*)");if(!f.isEmpty())start(f);});
 auto rescan=add("Actualiser SDR",[this]{reloadDevices();});Q_UNUSED(rescan);
 toolbar->removeAction(openAction);toolbar->removeAction(rescan);
 auto capAction=add("Capcodes",[this]{capcodes();});auto logAction=add("Journal",[this]{journal();});

 auto fileMenu=menuBar()->addMenu("Fichier");fileMenu->addAction(openAction);fileMenu->addAction("Exporter tous les résultats…",this,[this]{exportTable(allView_);});fileMenu->addAction("Quitter",this,&QWidget::close);
 auto reception=menuBar()->addMenu("Réception");reception->addAction(startAction);reception->addAction(stopAction);reception->addAction("SDR détectés et pilotes…",this,&Window::sdrDevices)->setObjectName("sdrDeviceManagerAction");
 menuBar()->addMenu("Capcodes")->addAction(capAction);menuBar()->addMenu("Décodage")->addAction("Redémarrer la chaîne",this,[this]{start(radio_.config.file);});menuBar()->addMenu("Outils")->addAction(logAction);
 auto viewMenu=menuBar()->addMenu("Affichage");auto help=menuBar()->addMenu("Aide");help->addAction("À propos",this,[this]{QMessageBox::information(this,"POCSAG SDR Pro","Version 0.1.22\nRTL-SDR direct / IQ CU8.\nInterprétation sélectionnable globalement et par capcode.\nALPHA par défaut ; TONE ONLY désactivé par défaut.\nPartage des messages lisibles uniquement sur activation explicite.\nAdaptateurs RTL-SDR, HackRF, Airspy/HF+, FUNcube et SoapySDR.\nQualification matérielle détaillée dans le rapport de version.");});
 auto receptionDialog=new QDialog(this);receptionDialog->setWindowTitle("Réglages de réception");auto receptionForm=new QFormLayout(receptionDialog);devices_=new QComboBox;devices_->addItems(Receiver::devices());receptionForm->addRow("Appareil SDR",devices_);reception->addAction("Réglages de réception…",receptionDialog,&QDialog::show);
  frequency_=new QDoubleSpinBox;frequency_->setDecimals(6);frequency_->setRange(.000001,4294.967295);frequency_->setValue(169.626);frequency_->setSuffix(" MHz");frequency_->setKeyboardTracking(false);receptionForm->addRow("Fréquence",frequency_);
 gain_=new QDoubleSpinBox;gain_->setRange(0,50);gain_->setValue(42);gain_->setSuffix(" dB");receptionForm->addRow("Gain",gain_);ppm_=new QDoubleSpinBox;ppm_->setRange(-200,200);ppm_->setSuffix(" PPM");receptionForm->addRow("Correction",ppm_);
 baud_=new QComboBox;baud_->addItems({"AUTO","512","1200","2400"});receptionForm->addRow("Débit POCSAG",baud_);protocol_=new QComboBox;protocol_->addItem("AUTO — POCSAG + FLEX",int(paging::SelectionMode::Auto));protocol_->addItem("POCSAG",int(paging::SelectionMode::Pocsag));protocol_->addItem("FLEX",int(paging::SelectionMode::Flex));protocol_->addItem("ReFLEX — décodeur indisponible",int(paging::SelectionMode::Reflex));if(auto* model=qobject_cast<QStandardItemModel*>(protocol_->model()))model->item(3)->setEnabled(false);receptionForm->addRow("Norme radio",protocol_);{QSettings protoPrefs(settingsFile_,QSettings::IniFormat);int saved=protoPrefs.value("rx/protocol",int(paging::SelectionMode::Auto)).toInt();int index=protocol_->findData(saved);protocol_->setCurrentIndex(index<0||saved==int(paging::SelectionMode::Reflex)?0:index);}connect(protocol_,&QComboBox::currentIndexChanged,this,[this]{QSettings prefs(settingsFile_,QSettings::IniFormat);prefs.setValue("rx/protocol",protocol_->currentData().toInt());prefs.sync();});status_=new ElidedLabel("Réception arrêtée");statusBar()->addWidget(status_,1);
 tabs_=new QTabWidget;layout->addWidget(tabs_,1);auto messagesPage=new QWidget;auto messagesLayout=new QVBoxLayout(messagesPage);tabs_->addTab(messagesPage,"Messages");messagesLayout->setContentsMargins(0,0,0,0);auto flexPage=new QWidget;auto flexLayout=new QVBoxLayout(flexPage);auto flexHelp=new QLabel("FLEX — trames réellement décodées (multimon-ng FLEX_NEXT). ReFLEX non disponible ; POCSAG conserve ses tableaux et journaux.");flexHelp->setWordWrap(true);flexLayout->addWidget(flexHelp);flexView_=new QTableView;flexView_->setModel(flexModel_);flexView_->setSelectionBehavior(QAbstractItemView::SelectRows);flexView_->setAlternatingRowColors(true);flexView_->horizontalHeader()->setStretchLastSection(true);flexLayout->addWidget(flexView_,1);flexModel_->setQuery("SELECT timestamp AS UTC,printf('%.6f',frequency/1000000.0) AS MHz,address AS Adresse,baud AS Baud,levels AS FSK,type AS Type,text AS Message,receiver AS Récepteur FROM flex_messages ORDER BY id DESC LIMIT 1000",db_);connect(flexView_,&QTableView::doubleClicked,this,[this](QModelIndex index){if(!index.isValid())return;auto row=index.row();QMessageBox::information(this,"Message FLEX — original",flexModel_->index(row,6).data().toString());});messagesLayout->setSpacing(0);
 sdrIndicator_=new QLabel;toolbar->addWidget(sdrIndicator_);quality_=new QLabel("Qualité : —");quality_->setToolTip("Mots POCSAG acceptés par BCH/parité / mots reçus depuis la connexion. Ce pourcentage ne mesure pas la couverture radio ni les messages manqués.");toolbar->addWidget(quality_);qualityBar_=new QProgressBar;qualityBar_->setRange(0,1000);qualityBar_->setValue(0);qualityBar_->setTextVisible(false);qualityBar_->setFixedSize(160,13);toolbar->addWidget(qualityBar_);protocolStatus_=new QLabel("AUTO : recherche POCSAG/FLEX");protocolStatus_->setObjectName("detectedProtocol");toolbar->addWidget(protocolStatus_);updateSdrIndicator();auto flowTimer=new QTimer(this);connect(flowTimer,&QTimer::timeout,this,&Window::updateSdrIndicator);flowTimer->start(250);frequencyDisplay_=new QLabel;frequencyDisplay_->setObjectName("rxFrequency");auto spacer=new QWidget;spacer->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);toolbar->addWidget(spacer);auto frequencyBox=new QFrame;frequencyBox->setObjectName("frequencyBox");auto frequencyLayout=new QVBoxLayout(frequencyBox);frequencyLayout->setContentsMargins(12,6,12,6);frequencyLayout->setSpacing(1);frequencyLayout->addWidget(frequencyDisplay_);frequencyMeta_=new QLabel;frequencyLayout->addWidget(frequencyMeta_);toolbar->insertWidget(toolbar->actions().first(),frequencyBox);
 auto spectrumPage=new QWidget;auto spectrumLayout=new QVBoxLayout(spectrumPage);tabs_->addTab(spectrumPage,"Spectre / Waterfall");tabs_->addTab(flexPage,"FLEX");spectrum_=new Spectrum;spectrumLayout->addWidget(spectrum_,1);spectrumLayout->setContentsMargins(0,0,0,0);
 auto split=new QSplitter(Qt::Vertical);messageSplit_=split;messagesLayout->addWidget(split,1);
 auto panel=[&](QString title,QSqlQueryModel* model,QTableView*& t,QLineEdit*& search){auto w=new QWidget;auto l=new QVBoxLayout(w);l->setContentsMargins(0,0,0,0);l->setSpacing(0);{auto titleLabel=new QLabel(model==saved_?QString("Messages des capcodes sélectionnés"):QString("Toute la Belgique — Tous les messages reçus"));titleLabel->setObjectName("messageSection");titleLabel->setMinimumHeight(36);auto header=new QHBoxLayout;header->setContentsMargins(0,0,0,0);header->addWidget(titleLabel,1);auto clear=new QPushButton("Effacer le filtre inférieur");clear->setObjectName(model==saved_?"clearLowerFilter":"clearUpperFilter");clear->setMinimumHeight(30);clear->hide();if(model==saved_)header->addWidget(clear);else clear->hide();auto latest=new QPushButton("Derniers messages");latest->setObjectName(model==saved_?"latestLower":"latestUpper");latest->setMinimumHeight(30);header->addWidget(latest);connect(clear,&QPushButton::clicked,this,[this]{savedSearch_->clear();});connect(latest,&QPushButton::clicked,this,[this,model]{auto table=model==saved_?savedView_:allView_;if(model==saved_)savedSearch_->clear();table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);table->model()->sort(-1,Qt::AscendingOrder);table->scrollToBottom();});l->addLayout(header);if(model==saved_){connect(this,&Window::lowerFilterChanged,clear,&QWidget::setVisible);connect(this,&Window::lowerFilterChanged,titleLabel,[titleLabel](bool active){titleLabel->setText(active?"MESSAGES DES CAPCODES SÉLECTIONNÉS — FILTRE ACTIF":"Messages des capcodes sélectionnés");});}}t=table(model);t->setAccessibleName(title);t->setMinimumHeight(100);l->addWidget(t,1);auto tv=t;auto context=new QMenu(tv);tv->setContextMenuPolicy(Qt::CustomContextMenu);connect(tv,&QWidget::customContextMenuRequested,this,[tv,context](QPoint pos){context->popup(tv->viewport()->mapToGlobal(pos));});auto find=new QDialog(this);find->setWindowTitle("Rechercher — "+title);auto form=new QFormLayout(find);search=new QLineEdit;search->setPlaceholderText("Message, capcode ou alias");form->addRow(search);context->addAction("Derniers messages",this,[this,tv]{tv->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);tv->model()->sort(-1,Qt::AscendingOrder);tv->scrollToBottom();});context->addAction("Historique — page précédente",this,[tv]{static_cast<MessageModel*>(tv->model())->showOlder();tv->scrollToTop();});context->addAction("Historique — page suivante",this,[tv]{static_cast<MessageModel*>(tv->model())->showNewer();tv->scrollToTop();});context->addAction("Historique — début",this,[tv]{static_cast<MessageModel*>(tv->model())->showFirst();tv->scrollToTop();});context->addAction("Rechercher…",find,&QDialog::show);context->addAction("Effacer la recherche",search,&QLineEdit::clear);context->addAction("Relire à voix haute",this,[this,tv]{replay(tv);});context->addAction("Copier",this,[this,tv]{copyTable(tv);});context->addAction("Exporter CSV…",this,[this,tv]{exportTable(tv);});connect(search,&QLineEdit::textChanged,this,[this]{refresh();});connect(tv,&QTableView::doubleClicked,this,[this,tv](QModelIndex idx){auto inspect=[this](QVariant eventId){
   struct Details { QString text,error; };
   auto read=[eventId](const QSqlDatabase& db){
    QSqlQuery q(db);
    q.prepare("SELECT text,raw_bits,alpha_candidate,numeric_candidate,decode_status,interpretation_policy,termination,payload_complete,function,corrected,event_uid,raw_codewords,capture_origin,type,timestamp FROM messages WHERE id=?");
    q.addBindValue(eventId);
    if(!q.exec())return Details{{},q.lastError().text()};
    if(!q.next())return Details{{},"Ce message n'est plus accessible dans la connexion actuelle."};
    return Details{messageInspection(q),{}};
   };
   auto showDetails=[this](const Details& details){
    if(!details.error.isEmpty()){
     QMessageBox::warning(this,"Inspection SQLite",details.error);
     return;
    }
    auto dialog=new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Message et interprétations — données conservées");
    dialog->resize(850,600);
    auto layout=new QVBoxLayout(dialog);
    auto text=new QPlainTextEdit(details.text,dialog);
    text->setReadOnly(true);
    layout->addWidget(text);
    if(asyncHistory_)dialog->open();
    else dialog->exec();
   };
   if(!asyncHistory_){showDetails(read(db_));return;}
   auto file=db_.databaseName();
   auto watcher=new QFutureWatcher<Details>(this);
   connect(watcher,&QFutureWatcher<Details>::finished,this,[this,watcher,file,showDetails]{
    watcher->deleteLater();
    if(db_.databaseName()==file)showDetails(watcher->result());
   });
   watcher->setFuture(QtConcurrent::run([file,read]{return readHistoryDatabase<Details>(file,read);}));
  };
  if(testStorage_&&!asyncHistory_)inspect(idx.data(Qt::UserRole));else static_cast<MessageModel*>(tv->model())->inspectRow(idx.row(),inspect);});split->addWidget(w);return w;};
 panel("TOUS LES MESSAGES POCSAG",all_,allView_,search_);panel("MESSAGES DES CAPCODES SÉLECTIONNÉS",saved_,savedView_,savedSearch_);split->setChildrenCollapsible(false);split->setHandleWidth(7);split->setStretchFactor(0,3);split->setStretchFactor(1,2);split->setSizes({600,400});
 auto scroll=viewMenu->addAction("Défilement automatique");scroll->setObjectName("autoScrollMessages");scroll->setCheckable(true);scroll->setChecked(true);connect(scroll,&QAction::toggled,this,[this](bool v){autoscroll_=v;});
 auto logControls=new QWidget(this);logControls->hide();auto logs=new QHBoxLayout(logControls);logging_=new QCheckBox("Enregistrement TXT");generalCopy_=new QCheckBox("Copie journal général");logPath_=new QLineEdit;auto choose=new QPushButton("Choisir un autre fichier…");logs->addWidget(logging_);logs->addWidget(generalCopy_);logs->addWidget(logPath_,1);logs->addWidget(choose);connect(choose,&QPushButton::clicked,this,[this]{auto f=QFileDialog::getSaveFileName(this,"Journal texte (ajout sans effacement)",logPath_->text(),"Texte (*.txt)");if(!f.isEmpty())logPath_->setText(f);});count_=nullptr;
 QSettings s;frequency_->setValue(s.value("frequency",169.626).toDouble());gain_->setValue(s.value("gain",42).toDouble());ppm_->setValue(s.value("ppm",0).toDouble());logPath_->setText(s.value("log",dir+"/general.txt").toString());logging_->setChecked(s.value("logging",false).toBool());generalCopy_->setChecked(s.value("generalCopy",true).toBool());restoreGeometry(s.value("geometry").toByteArray());
 setupOptions(startAction,stopAction,openAction,capAction,logAction,viewMenu,help);finishLayout();setupRemoteMenu(help);
 toolbar->setIconSize(QSize(22,22));toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);const QList<QStyle::StandardPixmap> icons={QStyle::SP_MediaPlay,QStyle::SP_MediaStop,QStyle::SP_DialogOpenButton,QStyle::SP_BrowserReload,QStyle::SP_FileDialogListView,QStyle::SP_FileIcon,QStyle::SP_ComputerIcon};int iconIndex=0;for(auto action:toolbar->actions())if(!qobject_cast<QWidgetAction*>(action)&&iconIndex<icons.size()){action->setIcon(style()->standardIcon(icons[iconIndex++]));action->setToolTip(action->text());}
 settingsAction->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));voiceAction_->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
 connectReceiver(&radio_);selectedRadio_=&radio_;refresh();

 QPixmap play(22,22);play.fill(Qt::transparent);{QPainter p(&play);p.setPen(Qt::NoPen);p.setBrush(QColor("#39d9ff"));p.drawPolygon(QPolygon{{6,3},{6,19},{19,11}});}startAction->setIcon(QIcon(play));QPixmap stop(22,22);stop.fill(Qt::transparent);{QPainter p(&stop);p.fillRect(4,4,15,15,QColor("#f24b4b"));}stopAction->setIcon(QIcon(stop));
 for(auto view:{allView_,savedView_}){for(int c=0;c<6;++c)view->setColumnWidth(c,c==0?110:c==2?115:c==5?85:95);if(view==savedView_)view->setColumnWidth(6,170);else{view->setColumnWidth(6,135);view->setColumnHidden(7,true);}}
 {QSettings columns(settingsFile_,QSettings::IniFormat);allView_->horizontalHeader()->restoreState(columns.value("ui/allColumns").toByteArray());savedView_->horizontalHeader()->restoreState(columns.value("ui/selectedColumns").toByteArray());}
 // Header state restores widths AND sorting. Live reception must always restart
 // in arrival order; otherwise a saved Message/Hour sort hides new arrivals.
 for(auto table:{allView_,savedView_}){table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);table->model()->sort(-1,Qt::AscendingOrder);}
 QTimer::singleShot(0,this,[this]{if(autoscroll_){allView_->scrollToBottom();savedView_->scrollToBottom();}});
 auto retryJournal=new QTimer(this);retryJournal->setInterval(10000);connect(retryJournal,&QTimer::timeout,this,[this]{journalWorker_->request(disabledTypes());});retryJournal->start();QTimer::singleShot(0,this,[this]{journalWorker_->request(disabledTypes());});
 initIngestion();
 setupPresentation();
}
Window::~Window(){if(remoteFeed_)remoteFeed_->stop();receiveWanted_=false;stopReceivers();QCoreApplication::sendPostedEvents(this,QEvent::MetaCall);stopIngestionWriter();pumpMessages();speech_.shutdown();if(pagerWorker_)pagerWorker_->shutdown();if(journalWorker_)journalWorker_->shutdown();storePreferences();saveOptions();QSettings s;s.setValue("frequency",frequency_->value());s.setValue("gain",gain_->value());s.setValue("ppm",ppm_->value());s.setValue("log",logPath_->text());s.setValue("logging",logging_->isChecked());s.setValue("generalCopy",generalCopy_->isChecked());s.setValue("geometry",saveGeometry());}
void Window::failure(QString message){technical(message);}
void Window::start(QString file){
 if(file.isEmpty()&&devices_->currentIndex()<0){technical("Aucun SDR accessible : vérifier le pilote Windows, les modules et les autres applications utilisant la clé");return;}receiveWanted_=true;radio_.stop();selectedBaud_=baud_->currentText().toInt();
 radio_.config={quint32(std::llround(frequency_->value()*1e6)),240000,int(gain_->value()*10),int(ppm_->value()),devices_->currentIndex(),file,selectedBaud_};QSettings prefs(settingsFile_,QSettings::IniFormat);radio_.config.deviceKey=devices_->currentData().toString();radio_.config.label=devices_->currentText();bool hack=radio_.config.deviceKey.startsWith("hackrf:");radio_.config.rate=prefs.value("rx/rate",hack?2000000:240000).toUInt();if(hack&&radio_.config.rate<2000000)radio_.config.rate=2000000;radio_.config.automaticGain=prefs.value("rx/agc",false).toBool();radio_.config.bandwidth=prefs.value("rx/bandwidth",0).toUInt();radio_.config.channelBandwidth=prefs.value("rx/channelBandwidth",21000).toUInt();radio_.config.squelch=prefs.value("rx/squelch",-160).toDouble();radio_.config.reconnect=prefs.value("rx/reconnect",true).toBool();radio_.config.vgaGain=prefs.value("rx/vga",20).toInt();if(radio_.config.deviceKey.startsWith("soapy:")||NativeRadio::supports(radio_.config.deviceKey)){auto c=NativeRadio::supports(radio_.config.deviceKey)?NativeRadio::capabilities(radio_.config.deviceKey):SoapyRadio::capabilities(radio_.config.deviceKey);if(!c.error.isEmpty()){technical(c.error);return;}QString prefix=NativeRadio::supports(radio_.config.deviceKey)?"native/"+radio_.config.deviceKey+"/":"soapy/"+radio_.config.deviceKey.mid(6)+"/";quint32 fallback=240000;if(!c.rates.isEmpty())fallback=quint32(*std::min_element(c.rates.begin(),c.rates.end(),[](double a,double b){return std::abs(a-240000)<std::abs(b-240000);}));radio_.config.rate=prefs.value(prefix+"rate",fallback).toUInt();radio_.config.automaticGain=c.agc&&prefs.value(prefix+"agc",radio_.config.deviceKey.startsWith("airspyhf:")).toBool();radio_.config.ppm=c.ppm?int(ppm_->value()):0;radio_.config.gain=int(std::clamp(gain_->value(),c.gainMin,c.gainMax)*10);radio_.config.bandwidth=c.bandwidth?prefs.value(prefix+"bandwidth",0).toUInt():0;radio_.config.antenna=prefs.value(prefix+"antenna").toString();}radio_.config.protocol=static_cast<paging::SelectionMode>(protocol_->currentData().toInt());selectReceiver(&radio_);radio_.start();
}
void Window::receivedFlex(quint64 address,int baud,int levels,QString type,QString text,quint32 frequency,QString receiver,QDateTime timestamp){
 if(!timestamp.isValid())timestamp=QDateTime::currentDateTimeUtc();
 QSqlQuery q(db_);
 q.prepare("INSERT INTO flex_messages(timestamp,frequency,address,baud,levels,type,text,receiver) VALUES(?,?,?,?,?,?,?,?)");
 q.addBindValue(timestamp.toUTC().toString(Qt::ISODateWithMs));
 q.addBindValue(qint64(frequency));
 q.addBindValue(QString::number(address));
 q.addBindValue(baud);q.addBindValue(levels);q.addBindValue(type);q.addBindValue(text);q.addBindValue(receiver);
 if(!q.exec()){technical("FLEX : erreur SQLite (message non persisté) : "+q.lastError().text());return;}
 q.finish();
 if(flexModel_)flexModel_->setQuery("SELECT timestamp AS UTC,printf('%.6f',frequency/1000000.0) AS MHz,address AS Adresse,baud AS Baud,levels AS FSK,type AS Type,text AS Message,receiver AS Récepteur FROM flex_messages ORDER BY id DESC LIMIT 1000",db_);
}
void Window::flushJournal(){pumpMessages();if(journalWorker_&&!journalWorker_->flush(disabledTypes()))technical("Délai dépassé pour la file TXT ; les messages restent en SQLite");}
void Window::refresh(){refreshHistory(false);}
void Window::refreshHistory(bool insertsOnly){
 if(historyMetadataReading_){historyMetadataAgain_=true;historyMetadataFull_|=!insertsOnly;return;}
 emit lowerFilterChanged(savedSearch_&&!savedSearch_->text().isEmpty());
 auto quote=[](QString value){value.replace("'","''");return value;};
 auto query=[&](bool saved,QString filter){QString select="SELECT printf('%07d',m.ric) AS Capcode,substr(m.timestamp,12,8) AS Heure,(substr(m.timestamp,9,2)||'/'||substr(m.timestamp,6,2)||'/'||substr(m.timestamp,1,4)) AS Date,'POCSAG' AS Mode,m.type AS Type,m.baud AS Vitesse,";if(saved)select+="c.alias AS Alias,";else select+="printf('%0.6f MHz',m.frequency/1000000.0) AS Fréquence,m.receiver AS Source,";select+="m.text AS Message FROM messages m LEFT JOIN capcodes c ON CAST(c.ric AS INTEGER)=CAST(m.ric AS INTEGER) WHERE 1=1 ";QStringList types{"'AMBIGUOUS'","'INCOMPLETE'"};if(allowAlpha_->isChecked())types<<"'ALPHA'";if(allowNumeric_->isChecked())types<<"'NUMERIC'";if(allowTone_->isChecked())types<<"'TONE'";if(allowDiagnostic_->isChecked())types<<"'DIAGNOSTIC'";select+=types.isEmpty()?"AND 0 ":"AND m.type IN ("+types.join(',')+") ";if(saved)select+="AND c.active=1 AND c.show_bottom=1 ";if(!filter.isEmpty()){filter=quote(filter);select+="AND (m.text LIKE '%"+filter+"%' OR printf('%07d',m.ric) LIKE '%"+filter+"%' OR c.alias LIKE '%"+filter+"%') ";}
 if(!saved){if(filterRic_&&!filterRic_->text().isEmpty())select+="AND m.ric="+QString::number(filterRic_->text().toUInt())+" ";if(filterAlias_&&!filterAlias_->text().isEmpty())select+="AND c.alias LIKE '%"+quote(filterAlias_->text())+"%' ";if(filterKeyword_&&!filterKeyword_->text().isEmpty())select+="AND m.text LIKE '%"+quote(filterKeyword_->text())+"%' ";if(filterFrequency_&&filterFrequency_->value()>0)select+="AND m.frequency="+QString::number(qRound64(filterFrequency_->value()*1e6))+" ";if(filterBaud_&&filterBaud_->currentIndex()>0)select+="AND m.baud="+filterBaud_->currentText()+" ";if(filterType_&&filterType_->currentIndex()>0)select+="AND m.type='"+filterType_->currentText()+"' ";if(filterFrom_){auto dt=QDateTime(filterFrom_->date(),filterFrom_->time(),QTimeZone("Europe/Brussels"));select+="AND julianday(m.timestamp)>=julianday('"+dt.toString(Qt::ISODate)+"') ";}if(filterTo_){auto dt=QDateTime(filterTo_->date(),filterTo_->time(),QTimeZone("Europe/Brussels"));select+="AND julianday(m.timestamp)<=julianday('"+dt.toString(Qt::ISODate)+"') ";}}return select+"ORDER BY m.id ASC";};
 struct Metadata{QList<QVariantList> capcodes;QHash<QString,QColor> colors;QString error;};
 auto read=[](const QSqlDatabase& db){
  Metadata result;
  QSqlQuery q(db);
  if(q.exec("SELECT printf('%07d',ric),color,alias,active,show_bottom,interpretation FROM capcodes ORDER BY ric"))
   while(q.next()){
    result.colors.insert(q.value(0).toString(),QColor(q.value(1).toString()));
    result.capcodes.append({q.value(0),q.value(1),q.value(2),q.value(3),q.value(4),q.value(5)});
   }
  if(q.lastError().isValid())result.error=q.lastError().text();
  return result;
 };
 auto apply=[this,insertsOnly,upper=query(false,search_->text()),lower=query(true,savedSearch_->text())](Metadata metadata)mutable{
  if(!metadata.error.isEmpty()){technical("Lecture des capcodes : "+metadata.error);if(refreshTimer_)refreshTimer_->start(500);return;}
  if(metadata.capcodes!=historyCapcodes_){insertsOnly=false;historyCapcodes_=std::move(metadata.capcodes);}
  static_cast<MessageModel*>(all_)->colors=metadata.colors;
  static_cast<MessageModel*>(saved_)->colors=metadata.colors;
 auto update=[this,insertsOnly](MessageModel* model,QTableView* view,const QString& sql){
  auto follow=[this,view]{auto bar=view->verticalScrollBar();return autoscroll_&&view->horizontalHeader()->sortIndicatorSection()<0&&bar->value()>=bar->maximum()-2;};
  auto wasFollowing=std::make_shared<bool>(false);
  auto check=[follow,wasFollowing]{return *wasFollowing=follow();};
  auto completed=[view,wasFollowing]{if(*wasFollowing)view->scrollToBottom();};
  if(testStorage_&&!asyncHistory_){if(model->apply(sql,db_,check(),insertsOnly))completed();}
  else model->applyAsync(sql,db_,insertsOnly,check,completed);
 };
 update(static_cast<MessageModel*>(all_),allView_,upper);
 update(static_cast<MessageModel*>(saved_),savedView_,lower);
 };
 if(testStorage_&&!asyncHistory_){apply(read(db_));return;}
 historyMetadataReading_=true;
 auto watcher=new QFutureWatcher<Metadata>(this);
 connect(watcher,&QFutureWatcher<Metadata>::finished,this,[this,watcher,apply]()mutable{
  historyMetadataReading_=false;
  if(!historyMetadataFull_)apply(watcher->result());
  watcher->deleteLater();
  if(historyMetadataAgain_){
   bool full=historyMetadataFull_;historyMetadataFull_=false;historyMetadataAgain_=false;
   refreshHistory(!full);
  }
 });
 watcher->setFuture(QtConcurrent::run([file=db_.databaseName(),read]{return readHistoryDatabase<Metadata>(file,read);}));

}
void Window::copyTable(QTableView* view){QStringList lines;for(const auto& idx:view->selectionModel()->selectedRows()){QStringList cells;for(int c=0;c<view->model()->columnCount();++c)cells<<view->model()->index(idx.row(),c).data(view==flexView_?Qt::DisplayRole:MessageModel::ExplicitRead).toString();lines<<cells.join('\t');}QApplication::clipboard()->setText(lines.join('\n'));}
void Window::exportTable(QTableView* view){
 auto path=QFileDialog::getSaveFileName(this,"Exporter les résultats",{},"CSV (*.csv)");if(path.isEmpty())return;auto model=qobject_cast<QSqlQueryModel*>(view->model());while(model->canFetchMore())model->fetchMore();QSaveFile f(path);if(!f.open(QIODevice::WriteOnly)){failure(f.errorString());return;}QTextStream out(&f);out.setEncoding(QStringConverter::Utf8);for(int r=-1;r<model->rowCount();++r){QStringList cells;for(int c=0;c<model->columnCount();++c){QString v=r<0?model->headerData(c,Qt::Horizontal).toString():model->index(r,c).data(view==flexView_?Qt::DisplayRole:MessageModel::ExplicitRead).toString();v.replace('"',"\"\"");cells<<"\""+v+"\"";}out<<cells.join(';')<<'\n';}out.flush();if(!f.commit())failure(f.errorString());
}
void Window::updateSdrIndicator(){if(!sdrIndicator_)return;auto measured=selectedRadio_?selectedRadio_:&radio_;auto words=measured->measuredWords(),rejected=qMin(words,measured->rejectedWords());if(words!=qualityWords_){qualityWords_=words;qualityRejected_=rejected;qualityActivity_.restart();}bool recent=measured->hasLiveIq()&&words&&qualityActivity_.isValid()&&qualityActivity_.elapsed()<3000;if(quality_)quality_->setText(recent?QString("Qualité BCH : %1 %").arg(100.0*(words-rejected)/words,0,'f',1):QString("Qualité BCH : —"));if(qualityBar_){qualityBar_->setValue(recent?int(1000.0*(words-rejected)/words):0);qualityBar_->setEnabled(recent);}int activeCount=radio_.hasLiveIq()?1:0;for(auto& r:extraRadios_)if(r->hasLiveIq())++activeCount;bool active=activeCount>0;sdrIndicator_->setText(active?(activeCount>1?QString("● SDR ACTIF (%1)").arg(activeCount):QString("● SDR ACTIF")):QString("● SDR INACTIF"));sdrIndicator_->setProperty("active",active);sdrIndicator_->style()->unpolish(sdrIndicator_);sdrIndicator_->style()->polish(sdrIndicator_);}
