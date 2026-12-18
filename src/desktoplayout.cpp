#include "window.h"
#include "dutchdelegate.h"
#include "nativeradio.h"
#include <QtWidgets>
#include <QSettings>
#include <QSqlQuery>
#include <QTimeZone>
#include <QDesktopServices>
#include "soapyradio.h"
#include "cpucaps.h"
#include <QJsonDocument>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
void Window::scheduleRefresh(){if(testStorage_&&!asyncHistory_)refreshHistory(true);else if(!refreshTimer_->isActive())refreshTimer_->start(16);}
void Window::storePreferences(){savePreferenceSnapshot(false);}
void Window::savePreferenceSnapshot(bool background){
 if(!tabs_)return;QVariantMap snapshot;snapshot.insert("ui/splitter",messageSplit_->saveState());snapshot.insert("ui/layoutVersion",2);snapshot.insert("ui/geometry",saveGeometry());snapshot.insert("ui/allColumns",allView_->horizontalHeader()->saveState());snapshot.insert("ui/selectedColumns",savedView_->horizontalHeader()->saveState());snapshot.insert("ui/tab",tabs_->currentIndex());snapshot.insert("rx/frequency",frequency_->value());snapshot.insert("rx/gain",gain_->value());snapshot.insert("rx/ppm",ppm_->value());snapshot.insert("rx/baud",baud_->currentText());snapshot.insert("rx/device",devices_->currentData());snapshot.insert("ui/scroll",autoscroll_);snapshot.insert("voice/enabled",speechSettings_.enabled);snapshot.insert("voice/muted",!speechSettings_.enabled);snapshot.insert("voice/id",speechSettings_.voice);snapshot.insert("voice/output",speechSettings_.output);snapshot.insert("voice/volume",speechSettings_.volume);snapshot.insert("voice/rate",speechSettings_.rate);snapshot.insert("voice/limit",speechSettings_.limit);snapshot.insert("voice/dropOldest",speechSettings_.dropOldest);
 auto write=[file=settingsFile_,snapshot]{
  QSettings settings(file,QSettings::IniFormat);
  for(auto i=snapshot.cbegin();i!=snapshot.cend();++i)
   if(settings.value(i.key())!=i.value())settings.setValue(i.key(),i.value());
  settings.sync();
 };
 if(background&&asyncHistory_){preferencePool_.start(std::move(write));return;}
 preferencePool_.waitForDone();
 write();
}
void Window::finishLayout(){
 refreshTimer_=new QTimer(this);refreshTimer_->setObjectName("historyRefresh");refreshTimer_->setSingleShot(true);connect(refreshTimer_,&QTimer::timeout,this,[this]{refreshHistory(true);});
 QSettings s(settingsFile_,QSettings::IniFormat);if(s.value("ui/layoutVersion",0).toInt()==2)messageSplit_->restoreState(s.value("ui/splitter").toByteArray());else QTimer::singleShot(0,this,[this]{int h=messageSplit_->height();messageSplit_->setSizes({h*3/5,h*2/5});});restoreGeometry(s.value("ui/geometry").toByteArray());allView_->horizontalHeader()->restoreState(s.value("ui/allColumns").toByteArray());savedView_->horizontalHeader()->restoreState(s.value("ui/selectedColumns").toByteArray());tabs_->setCurrentIndex(s.value("ui/tab",0).toInt());autoscroll_=s.value("ui/scroll",true).toBool();if(auto action=findChild<QAction*>("autoScrollMessages"))action->setChecked(autoscroll_);
 for(auto spin:{frequency_,gain_,ppm_})spin->blockSignals(true);frequency_->setValue(s.value("rx/frequency",frequency_->value()).toDouble());gain_->setValue(s.value("rx/gain",gain_->value()).toDouble());ppm_->setValue(s.value("rx/ppm",ppm_->value()).toDouble());for(auto spin:{frequency_,gain_,ppm_})spin->blockSignals(false);baud_->setCurrentText(s.value("rx/baud",baud_->currentText()).toString());reloadDevices();
 speechSettings_={!s.value("voice/muted",false).toBool(),s.value("voice/id").toString(),s.value("voice/output").toString(),s.value("voice/volume",80).toInt(),s.value("voice/rate",0).toInt(),s.value("voice/limit",50).toInt(),s.value("voice/dropOldest",false).toBool()};if(speechSettings_.voice.isEmpty())for(auto& voice:SpeechService::voices())if(voice.french){speechSettings_.voice=voice.id;break;}
 auto toolbar=findChild<QToolBar*>();voiceAction_=new QAction("Voix : OFF",this);voiceAction_->setObjectName("voiceMaster");voiceAction_->setCheckable(true);voiceAction_->setChecked(speechSettings_.enabled);voiceAction_->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));toolbar->insertAction(toolbar->actions().value(3),voiceAction_);auto voiceButton=qobject_cast<QToolButton*>(toolbar->widgetForAction(voiceAction_));if(voiceButton)voiceButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);auto updateVoice=[this](bool on){voiceAction_->setText(on?"Voix autorisées":"VOIX COUPÉES");speechSettings_.enabled=on;speech_.configure(speechSettings_);storePreferences();};connect(voiceAction_,&QAction::toggled,this,updateVoice);voiceAction_->setText(speechSettings_.enabled?"Voix autorisées":"VOIX COUPÉES");
 speech_.configure(speechSettings_);connect(&speech_,&SpeechService::diagnostic,this,&Window::technical);connect(&speech_,&SpeechService::problem,this,&Window::technical);connect(&speech_,&SpeechService::skipped,this,&Window::technical);speech_.start();
 journalWorker_=std::make_unique<JournalWorker>(db_.databaseName());connect(journalWorker_.get(),&JournalWorker::problem,this,&Window::technical);journalWorker_->start();
 auto tools=new QMenu("Outils",this);QMenu *file=nullptr,*rx=nullptr,*caps=nullptr,*logs=nullptr,*view=nullptr,*help=nullptr;auto actions=menuBar()->actions();for(auto action:actions){auto menu=action->menu();if(!menu)continue;auto title=menu->title();if(title=="Fichier")file=menu;else if(title=="Réception")rx=menu;else if(title=="Capcodes")caps=menu;else if(title=="Journal")logs=menu;else if(title=="Affichage")view=menu;else if(title=="Aide")help=menu;else tools->addMenu(menu);}menuBar()->clear();menuBar()->addMenu(file);rx->setTitle("Récepteur");menuBar()->addMenu(rx);menuBar()->addMenu(caps);logs->setTitle("Enregistrements");menuBar()->addMenu(logs);menuBar()->addMenu(tools);menuBar()->addMenu(view);menuBar()->addMenu(help);
 auto receiveSettings=new QDialog(this);receiveSettings->setWindowTitle("Réglages de réception");auto receiveForm=new QFormLayout(receiveSettings);for(auto entry:QList<QPair<QString,QWidget*>>{{"Appareil SDR",devices_},{"Fréquence",frequency_},{"Gain",gain_},{"Correction PPM",ppm_},{"Débit",baud_}})receiveForm->addRow(entry.first,entry.second);rx->addAction("Réglages de réception…",receiveSettings,&QDialog::show);
 logs->addAction("Fichiers TXT et profils personnalisés…",this,&Window::txtProfiles);logs->addAction("Emplacement des données SQLite…",this,&Window::storageOptions);
 auto general=logs->addAction("Journal général quotidien ON/OFF");general->setCheckable(true);general->setChecked(generalCopy_->isChecked());connect(general,&QAction::toggled,generalCopy_,&QCheckBox::setChecked);connect(generalCopy_,&QCheckBox::toggled,general,&QAction::setChecked);auto selected=logs->addAction("Journal des capcodes ON/OFF");selected->setCheckable(true);selected->setChecked(selectedLogging_->isChecked());connect(selected,&QAction::toggled,selectedLogging_,&QCheckBox::setChecked);connect(selectedLogging_,&QCheckBox::toggled,selected,&QAction::setChecked);
 auto recordState=new QLabel;recordState->setObjectName("legacyTxtState");statusBar()->addPermanentWidget(recordState);auto updateRecord=[this,recordState]{recordState->setText(QString("TXT général : %1 | capcodes : %2").arg(generalCopy_->isChecked()?"ON":"OFF",selectedLogging_->isChecked()?"ON":"OFF"));saveOptions();};connect(generalCopy_,&QCheckBox::toggled,this,updateRecord);connect(selectedLogging_,&QCheckBox::toggled,this,updateRecord);updateRecord();
 sourcesMenu_=rx->addMenu("Source du spectre et fréquence affichée");refreshSources();rx->addAction("Récepteurs supplémentaires…",this,&Window::additionalReceivers);rx->addAction("Arrêter tous les récepteurs",this,&Window::stopReceivers);
 auto updateSupport=[this]{QSignalBlocker gainBlock(gain_),ppmBlock(ppm_);auto key=devices_->currentData().toString();bool soapy=key.startsWith("soapy:")||NativeRadio::supports(key);gain_->setEnabled(!soapy);ppm_->setEnabled(!soapy);if(!soapy)gain_->setRange(0,key.startsWith("hackrf:")?40:50);};connect(devices_,&QComboBox::currentIndexChanged,this,[updateSupport]{updateSupport();});updateSupport();
 auto language=view->addAction("Traduction NL → FR");
 language->setCheckable(true);
 language->setChecked(s.value("ui/translateNL",true).toBool());
 auto translation=new QCheckBox("Traduction NL → FR",toolbar);
 translation->setObjectName("translationNL");
 translation->setToolTip("Traduction locale indicative des expressions reconnues. L’original fait foi.");
 translation->setChecked(language->isChecked());
 translation->setLayoutDirection(Qt::RightToLeft);
 translation->setStyleSheet("QCheckBox::indicator{width:26px;height:15px;border-radius:7px;background:#627589}QCheckBox::indicator:checked{background:#28c64b}");
 toolbar->addWidget(translation);
 allView_->setItemDelegateForColumn(8,new DutchDelegate(allView_));
 savedView_->setItemDelegateForColumn(7,new DutchDelegate(savedView_));
 for(auto table:{allView_,savedView_})table->setProperty("nlfr",language->isChecked());
 connect(translation,&QCheckBox::toggled,language,&QAction::setChecked);
 connect(language,&QAction::toggled,translation,&QCheckBox::setChecked);
 connect(language,&QAction::toggled,this,[this](bool on){
    QSettings prefs(settingsFile_,QSettings::IniFormat);prefs.setValue("ui/translateNL",on);
    for(auto table:{allView_,savedView_}){
        bool bottom=table->verticalScrollBar()->value()==table->verticalScrollBar()->maximum();
        int first=table->rowAt(0);
        table->setProperty("nlfr",on);
        table->verticalHeader()->setDefaultSectionSize((on?2:1)*(textSize_==0?24:textSize_==1?29:34));
        if(bottom)table->scrollToBottom();
        else if(first>=0)table->scrollTo(table->model()->index(first,0),QAbstractItemView::PositionAtTop);
        table->viewport()->update();
    }
 });
 auto latest=view->addMenu("Derniers messages");for(auto entry:QList<QPair<QString,QTableView*>>{{"Tous les messages",allView_},{"Capcodes sélectionnés",savedView_}})latest->addAction(entry.first,this,[entry]{entry.second->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);entry.second->model()->sort(-1,Qt::AscendingOrder);entry.second->scrollToBottom();});auto latestButton=toolbar->addAction(style()->standardIcon(QStyle::SP_ArrowDown),"Derniers messages");latestButton->setToolTip("Derniers messages : rétablir l’ordre d’arrivée et rejoindre le bas du tableau");connect(latestButton,&QAction::triggered,this,[this]{auto table=savedView_->hasFocus()?savedView_:allView_;table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);table->model()->sort(-1,Qt::AscendingOrder);table->scrollToBottom();});
 auto sourceColumn=view->addAction("Afficher la colonne Source SDR");sourceColumn->setCheckable(true);connect(sourceColumn,&QAction::toggled,this,[this](bool visible){allView_->setColumnHidden(7,!visible);});
 tools->addAction("Synthèse vocale Windows…",this,&Window::speechOptions);tools->addAction("Arrêter la lecture vocale",&speech_,&SpeechService::stopSpeaking);rx->addAction("Paramètres matériels…",this,&Window::receiverOptions);
 tools->addAction("Diagnostic matériel et CPU…",this,[this]{QString diagnostic;auto found=SoapyRadio::devices(&diagnostic);QMessageBox::information(this,"Capacités et pilotes",diagnostic+"\n\n"+QString::fromUtf8(QJsonDocument(cpuCapabilities()).toJson())+"\nUne famille ne peut être déclarée testée sans appareil réel. Modules supplémentaires requis pour Airspy, SDRplay, Lime, bladeRF, Pluto, USRP et Funcube.");});
 auto pagerMenu=tools->addMenu("PrivateRadio — audio et préparation");pagerMenu->addAction("Dossier des annonces vocales…",this,&Window::pagerOptions);pagerMenu->addAction("État : transport distant non raccordé",this,[this]{QMessageBox::information(this,"PrivateRadio","WAV PCM et manifeste JSON locaux, file persistante. Aucun serveur officiel contacté. L’adaptateur HTTPS LAB est testé séparément ; le raccordement attend l’API réelle.");});startPagerWorker();
 technical("Diagnostic voix : base utilisée="+db_.databaseName()+" ; préférences="+settingsFile_+" ; coupure générale="+QString::number(!speechSettings_.enabled)+" ; volume="+QString::number(speechSettings_.volume)+" ; sortie="+(speechSettings_.output.isEmpty()?QString("Windows par défaut"):QString("SAPI configurée")));

 auto autostart=rx->addAction("Réception automatique à l'ouverture");autostart->setCheckable(true);autostart->setChecked(s.value("rx/autostart",false).toBool());connect(autostart,&QAction::toggled,this,[this](bool value){QSettings s(settingsFile_,QSettings::IniFormat);s.setValue("rx/autostart",value);});
 auto startup=tools->addAction("Lancer avec Windows");startup->setCheckable(true);startup->setChecked(s.value("windows/startup",false).toBool());connect(startup,&QAction::toggled,this,[this](bool value){
#ifdef Q_OS_WIN
 QSettings run("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",QSettings::NativeFormat);if(value)run.setValue("POCSAG-SDR-Pro","\""+QDir::toNativeSeparators(QCoreApplication::applicationFilePath())+"\"");else run.remove("POCSAG-SDR-Pro");
#endif
 QSettings prefs(settingsFile_,QSettings::IniFormat);prefs.setValue("windows/startup",value);});
 auto filters=new QDialog(this);filters->setWindowTitle("Filtres d'affichage — historique et journaux inchangés");auto form=new QFormLayout(filters);filterRic_=new QLineEdit;filterAlias_=new QLineEdit;filterKeyword_=new QLineEdit;filterFrequency_=new QDoubleSpinBox;filterFrequency_->setRange(0,6000);filterFrequency_->setDecimals(6);filterFrequency_->setSpecialValueText("Toutes");filterFrequency_->setSuffix(" MHz");filterBaud_=new QComboBox;filterBaud_->addItems({"Tous","512","1200","2400"});filterType_=new QComboBox;filterType_->addItems({"Tous","ALPHA","NUMERIC","TONE","DIAGNOSTIC","AMBIGUOUS","INCOMPLETE"});filterFrom_=new QDateTimeEdit(QDateTime(QDate(1970,1,1),QTime(0,0)));filterTo_=new QDateTimeEdit(QDateTime(QDate(2100,1,1),QTime(0,0)));for(auto edit:{filterFrom_,filterTo_}){edit->setCalendarPopup(true);edit->setDisplayFormat("dd/MM/yyyy HH:mm:ss");}form->addRow("Capcode exact",filterRic_);form->addRow("Nom personnalisé",filterAlias_);form->addRow("Mot-clé",filterKeyword_);form->addRow("Fréquence",filterFrequency_);form->addRow("Vitesse",filterBaud_);form->addRow("Type",filterType_);form->addRow("Depuis (Bruxelles)",filterFrom_);form->addRow("Jusqu'à (Bruxelles)",filterTo_);auto buttons=new QDialogButtonBox(QDialogButtonBox::Apply|QDialogButtonBox::Reset|QDialogButtonBox::Close);form->addRow(buttons);connect(buttons->button(QDialogButtonBox::Apply),&QPushButton::clicked,this,&Window::refresh);connect(buttons->button(QDialogButtonBox::Reset),&QPushButton::clicked,this,[this]{filterRic_->clear();filterAlias_->clear();filterKeyword_->clear();filterFrequency_->setValue(0);filterBaud_->setCurrentIndex(0);filterType_->setCurrentIndex(0);filterFrom_->setDateTime(QDateTime(QDate(1970,1,1),QTime(0,0)));filterTo_->setDateTime(QDateTime(QDate(2100,1,1),QTime(0,0)));refresh();});connect(buttons,&QDialogButtonBox::rejected,filters,&QDialog::hide);tools->addAction("Rechercher / filtrer l'historique…",filters,&QDialog::show);
 logs->addAction("Ouvrir le fichier TXT actif",this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(generalJournalPath(QDateTime::currentDateTimeUtc())));});
 connect(messageSplit_,&QSplitter::splitterMoved,this,[this]{storePreferences();});auto prefsTimer=new QTimer(this);prefsTimer->setObjectName("preferenceSave");connect(prefsTimer,&QTimer::timeout,this,[this]{savePreferenceSnapshot(true);});prefsTimer->start(30000);auto spaceTimer=new QTimer(this);spaceTimer->setObjectName("storageStatus");connect(spaceTimer,&QTimer::timeout,this,[this,spaceTimer]{
  if(spaceTimer->property("checking").toBool())return;
  QStringList paths{QFileInfo(db_.databaseName()).absolutePath()};
  if(generalCopy_->isChecked())paths<<root_->text();
  if(selectedLogging_->isChecked())paths<<QFileInfo(selectedLogPath_->text()).absolutePath();
  paths.removeAll(QString{});paths.removeDuplicates();
  auto watcher=new QFutureWatcher<QString>(this);
  spaceTimer->setProperty("checking",true);
  connect(watcher,&QFutureWatcher<QString>::finished,this,[this,spaceTimer,watcher]{
   spaceTimer->setProperty("checking",false);
   const QString low=watcher->result();watcher->deleteLater();
   if(!low.isEmpty())technical("Espace disque faible : "+low+" — libérez de l'espace pour préserver SQLite et les journaux.");
  });
  watcher->setFuture(QtConcurrent::run([paths]{
   for(const auto& path:paths){QStorageInfo storage(path);if(storage.isValid()&&storage.isReady()&&storage.bytesAvailable()<256LL*1024*1024)return storage.rootPath();}
   return QString{};
  }));
 });spaceTimer->start(60000);
 frequencyDisplay_->setText(QString::number(frequency_->value(),'f',6)+" MHz");
 connect(spectrum_,&Spectrum::tuneRequested,this,[this](qint64 hz){if(selectedRadio_&&selectedRadio_!=&radio_){auto r=selectedRadio_;bool running=r->isRunning();r->stop();r->config.frequency=quint32(hz);if(running)r->start();selectReceiver(r);}else frequency_->setValue(hz/1e6);});
 spectrum_->loadSettings(s);spectrum_->saveSettings(s);view->addAction("Réglages spectre / waterfall…",this,&Window::spectrumOptions)->setObjectName("spectrumSettingsAction");
 if(!testStorage_&&s.value("rx/autostart",false).toBool())QTimer::singleShot(0,this,[this]{start();});
}
