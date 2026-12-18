#include "window.h"
#include "presentationwidgets.h"
#include "messagemodel.h"
#include <QtWidgets>
#include <QSettings>
#include <QSqlQuery>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif
class AliasBadge:public QStyledItemDelegate{
public:using QStyledItemDelegate::QStyledItemDelegate;
 void paint(QPainter* p,const QStyleOptionViewItem& input,const QModelIndex& index)const override{
  auto model=static_cast<const MessageModel*>(index.model());if(!model->glacier||index.data().toString().isEmpty()){QStyledItemDelegate::paint(p,input,index);return;}
  QStyleOptionViewItem option(input);initStyleOption(&option,index);QString text=option.text;option.text.clear();auto style=option.widget?option.widget->style():QApplication::style();style->drawControl(QStyle::CE_ItemViewItem,&option,p,option.widget);
  QColor color=model->colors.value(index.siblingAtColumn(0).data().toString(),QColor("#15803D"));if(!color.isValid())color=QColor("#15803D");QColor background=QColor::fromRgbF(.84+.16*color.redF(),.84+.16*color.greenF(),.84+.16*color.blueF());QColor ink=color;while(ink.lightnessF()>.32)ink=ink.darker(120);
  p->save();QFont font=option.font;font.setBold(true);p->setFont(font);int width=qMin(option.rect.width()-8,QFontMetrics(font).horizontalAdvance(text)+16);QRect badge(option.rect.left()+4,option.rect.top()+4,qMax(0,width),option.rect.height()-8);p->setPen(Qt::NoPen);p->setBrush(background);p->drawRoundedRect(badge,3,3);p->setPen(ink);p->drawText(badge.adjusted(7,0,-3,0),Qt::AlignVCenter,QFontMetrics(font).elidedText(text,Qt::ElideRight,qMax(0,width-10)));p->restore();
 }
};
void Window::setupPresentation(){
 QSettings prefs(settingsFile_,QSettings::IniFormat);glacier_=prefs.value("ui/theme","glacier").toString()!="dark";textSize_=qBound(0,prefs.value("ui/textSize",1).toInt(),2);
 QMenu* view=nullptr;for(auto a:menuBar()->actions())if(a->text()=="Affichage")view=a->menu();
 if(view){auto themes=view->addMenu("Thème");auto group=new QActionGroup(this);for(auto pair:QList<QPair<QString,bool>>{{"Clair Professionnel — Bleu Glacier",true},{"Sombre — Ancien thème",false}}){auto a=themes->addAction(pair.first);a->setObjectName(pair.second?"themeGlacier":"themeDark");a->setCheckable(true);a->setChecked(glacier_==pair.second);group->addAction(a);connect(a,&QAction::triggered,this,[this,pair]{glacier_=pair.second;QSettings s(settingsFile_,QSettings::IniFormat);s.setValue("ui/theme",glacier_?"glacier":"dark");s.sync();applyPresentation();});}
 auto sizes=view->addMenu("Taille du texte");auto sizesGroup=new QActionGroup(this);QStringList names{"Compacte","Normale","Grande"};for(int i=0;i<3;++i){auto a=sizes->addAction(names[i]);a->setObjectName("textSize"+QString::number(i));a->setCheckable(true);a->setChecked(textSize_==i);sizesGroup->addAction(a);connect(a,&QAction::triggered,this,[this,i]{textSize_=i;QSettings s(settingsFile_,QSettings::IniFormat);s.setValue("ui/textSize",i);s.sync();applyPresentation();});}}
 auto card=findChild<QFrame*>("frequencyBox");card->setFocusPolicy(Qt::StrongFocus);card->setCursor(Qt::PointingHandCursor);card->setAccessibleName("Changer la fréquence");card->setToolTip("Cliquer pour changer la fréquence");card->installEventFilter(this);for(auto label:card->findChildren<QLabel*>())label->setAttribute(Qt::WA_TransparentForMouseEvents);
 savedView_->setItemDelegateForColumn(6,new AliasBadge(savedView_));sdrIndicator_->setObjectName("sdrState");quality_->setObjectName("bchQuality");
 auto toolbar=findChild<QToolBar*>();for(auto action:toolbar->actions()){action->setProperty("presentationIcon",QVariant::fromValue(action->icon()));action->setToolTip(action->toolTip().isEmpty()?action->text():action->toolTip());auto button=qobject_cast<QToolButton*>(toolbar->widgetForAction(action));if(button){button->setMinimumSize(38,34);if(action->text().contains("Démarrer"))button->setObjectName("startSdr");}}
 if(auto voiceButton=qobject_cast<QToolButton*>(toolbar->widgetForAction(voiceAction_))){auto menu=new QMenu(voiceButton);menu->addAction("Paramètres vocaux…",this,&Window::speechOptions);menu->addAction("Arrêter la lecture",&speech_,&SpeechService::stopSpeaking);voiceButton->setMenu(menu);voiceButton->setPopupMode(QToolButton::MenuButtonPopup);}
 QPixmap appIcon(32,32);appIcon.fill(Qt::transparent);{QPainter p(&appIcon);p.setRenderHint(QPainter::Antialiasing);p.setBrush(QColor("#1769AA"));p.setPen(Qt::NoPen);p.drawRoundedRect(QRect(0,0,32,32),5,5);p.setPen(QPen(Qt::white,2));p.drawEllipse(QPoint(16,13),2,2);p.drawLine(16,16,11,27);p.drawLine(16,16,21,27);p.drawArc(QRect(4,3,24,24),25*16,130*16);p.drawArc(QRect(8,7,16,16),25*16,130*16);}setWindowIcon(QIcon(appIcon));
 qualityBar_->setFixedSize(180,17);presentationState_=new QLabel;presentationState_->setObjectName("serviceStates");statusBar()->addPermanentWidget(presentationState_);status_->setMaximumWidth(400);status_->setMinimumWidth(100);
 if(auto old=findChild<QLabel*>("legacyTxtState"))old->hide();auto dataLocation=new ElidedLabel;dataLocation->setObjectName("storageLocation");dataLocation->setMaximumWidth(230);dataLocation->setText(QDir::toNativeSeparators(QFileInfo(db_.databaseName()).absolutePath()));dataLocation->setToolTip("Emplacement des données : "+QDir::toNativeSeparators(QFileInfo(db_.databaseName()).absolutePath()));statusBar()->insertPermanentWidget(0,dataLocation);
 auto timer=new QTimer(this);timer->setObjectName("presentationStatus");connect(timer,&QTimer::timeout,this,&Window::updatePresentationState);timer->start(2000);applyPresentation();adaptPresentation();
}
void Window::applyPresentation(){
 const QString bg=glacier_?"#F0F4F8":"#071425",top=glacier_?"#F8FBFF":"#061629",ink=glacier_?"#172C3E":"#e6eefb",field=glacier_?"#FFFFFF":"#0b1e33",border=glacier_?"#C4D7E8":"#385775",alternate=glacier_?"#E8F2FC":"#050d18",header=glacier_?"#DCEAF7":"#11365e",selected=glacier_?"#B7DCFA":"#005dc8";
 QString css=QString(R"(QMainWindow,QDialog,QMenu{background:%1} QWidget{color:%2;font-family:'Segoe UI';font-size:14px} QToolBar,QMenuBar,QStatusBar,QMenuBar::item{background:transparent;border:0;padding:3px} QMenuBar::item{padding:5px 12px} QMenuBar::item:selected,QMenu::item:selected{background:%4;color:%2} QMenu::item{padding:7px 26px} QToolBar{spacing:6px} QToolBar QLabel,QFrame#frequencyBox QLabel{background:transparent} QPushButton,QToolButton{background:%5;border:1px solid %6;border-radius:5px;padding:5px 8px} QPushButton:hover,QToolButton:hover{background:%4;border-color:#72A9D5} QPushButton:disabled,QToolButton:disabled{color:#7E8B99;background:%1} QToolButton#startSdr{background:#009447;border-color:#0C8545} QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QDateTimeEdit,QPlainTextEdit,QTextEdit{background:%5;border:1px solid %6;border-radius:3px;padding:5px;selection-background-color:%4;selection-color:%2} QGroupBox{border:1px solid %6;border-radius:5px;margin-top:14px;padding:12px} QGroupBox::title{subcontrol-origin:margin;left:10px;padding:0 5px} QHeaderView::section{background:%9;color:%2;padding:5px;border:0;border-right:1px solid %6;border-bottom:1px solid %6;font-size:14px;font-weight:600} QTableView,QTreeView,QListView{background:%5;alternate-background-color:%8;selection-background-color:%4;selection-color:%2;gridline-color:%6;border:1px solid %6} QTabWidget::pane{border:0} QTabBar::tab{background:%7;color:%2;border:1px solid %6;padding:9px 22px;font-size:15px;font-weight:600;border-top-left-radius:5px;border-top-right-radius:5px} QTabBar::tab:selected{background:#086BAE;color:white} QLabel#messageSection{background:rgba(12,65,112,212);color:white;font-size:17px;font-weight:600;padding:0 12px;border-top-left-radius:6px} QSplitter::handle{background:transparent;height:8px} QFrame#frequencyBox{background:transparent;border:1px solid %6;border-radius:6px} QLabel#rxFrequency{font-size:23px;font-weight:600;color:%2;background:transparent} QLabel#sdrState{font-weight:700;padding:4px 9px;border-radius:5px} QLabel#sdrState[active="true"]{background:#BCF3C8;color:#126B30} QLabel#sdrState[active="false"]{background:#FCE4E4;color:#B91C1C} QProgressBar{background:%7;border:1px solid %6;border-radius:8px} QProgressBar::chunk{background:#16A34A;border-radius:7px} QCheckBox::indicator{width:18px;height:18px;border:1px solid #829EB5;background:%5;border-radius:3px} QCheckBox::indicator:checked{background:#1769AA;border:3px solid #7DB9E8} QCheckBox::indicator:disabled{background:%7} QScrollBar:vertical{background:%1;width:15px} QScrollBar::handle:vertical{background:#9FBBD1;min-height:25px;border-radius:4px} QToolTip{background:%3;color:%2;border:1px solid %6} QLabel#serviceStates{font-size:12px;padding:5px} )").arg(bg,ink,top,selected,field,border,header,alternate).arg(glacier_?"rgba(183,212,237,146)":"rgba(17,54,94,160)");

#ifdef Q_OS_WIN
 COLORREF caption=glacier_?RGB(220,234,247):RGB(6,22,41),captionInk=glacier_?RGB(23,44,62):RGB(230,238,251);BOOL dark=!glacier_;auto hwnd=reinterpret_cast<HWND>(winId());DwmSetWindowAttribute(hwnd,35,&caption,sizeof(caption));DwmSetWindowAttribute(hwnd,36,&captionInk,sizeof(captionInk));DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
#endif
 setStyleSheet(css);update();for(auto action:findChild<QToolBar*>()->actions()){if(qobject_cast<QWidgetAction*>(action))continue;QPixmap icon(26,26);icon.fill(Qt::transparent);QPainter paint(&icon);paint.setRenderHint(QPainter::Antialiasing);QColor color(glacier_?"#075B91":"#a7d7ff");paint.setPen(QPen(color,2));auto name=action->text();if(name.contains("Démarrer")){paint.setPen(Qt::NoPen);paint.setBrush(glacier_?Qt::white:QColor("#39d9ff"));paint.drawPolygon(QPolygon{{7,3},{7,23},{23,13}});}else if(name.contains("Arrêter tous")){paint.fillRect(5,5,16,16,QColor("#DC2626"));}else if(action==voiceAction_){paint.drawLine(3,10,7,10);paint.drawLine(3,16,7,16);paint.drawLine(3,10,3,16);paint.drawPolygon(QPolygon{{7,10},{13,5},{13,21},{7,16}});paint.drawArc(QRect(11,4,12,18),-70*16,140*16);}else if(name=="Capcodes"){for(int x:{5,13,21})paint.drawEllipse(QPoint(x,7),3,3);paint.drawArc(QRect(1,12,24,18),0,180*16);}else if(name.contains("Derniers")){paint.drawLine(13,3,13,20);paint.drawLine(6,13,13,20);paint.drawLine(13,20,20,13);paint.drawLine(5,24,21,24);}else if(name.contains("Paramètres")){paint.drawEllipse(QPoint(13,13),7,7);paint.drawEllipse(QPoint(13,13),2,2);for(int angle=0;angle<8;++angle){paint.save();paint.translate(13,13);paint.rotate(angle*45);paint.drawLine(0,8,0,12);paint.restore();}}else{paint.drawRoundedRect(QRect(5,2,16,22),2,2);for(int y:{8,13,18})paint.drawLine(9,y,17,y);}paint.end();action->setIcon(QIcon(icon));}int px=textSize_==0?13:textSize_==1?15:18;for(auto table:{allView_,savedView_}){auto m=static_cast<MessageModel*>(table->model());m->glacier=glacier_;m->pixelSize=px;table->setStyleSheet(QString("QTableView{font-family:'%1';font-size:%2px;background:transparent;alternate-background-color:%3}").arg(glacier_?"Segoe UI":"Consolas").arg(px).arg(glacier_?"rgba(75,150,225,22)":"rgba(0,4,10,90)"));QFont f(glacier_?"Segoe UI":"Consolas");f.setPixelSize(px);table->setFont(f);table->verticalHeader()->setMinimumSectionSize(20);table->verticalHeader()->setDefaultSectionSize((table->property("nlfr").toBool()?2:1)*(textSize_==0?24:textSize_==1?29:34));table->viewport()->update();}updateSdrIndicator();updatePresentationState();
}
void Window::updatePresentationState(){
 if(frequencyMeta_){auto r=selectedRadio_?selectedRadio_:&radio_;QString baud=r->isRunning()?(r->config.baud?QString::number(r->config.baud):QString("AUTO")):baud_->currentText();const QString mode=r->isRunning()?(r->config.protocol==paging::SelectionMode::Auto?QString("AUTO"):r->config.protocol==paging::SelectionMode::Flex?QString("FLEX"):QString("POCSAG")):(protocol_?protocol_->currentText():QString("POCSAG"));frequencyMeta_->setText(mode=="FLEX"?"Mode : FLEX":"Mode : "+mode.section(" —",0,0)+"  |  POCSAG : "+baud+(baud=="AUTO"?QString{}:QString(" bauds")));}
 if(!presentationState_||presentationReading_)return;
 struct Status{bool eligible=false;QString error;};
 const auto audio=pagerSettings_.audioRoot;
 auto read=[audio](const QSqlDatabase& db){
  Status result;QSqlQuery q(db);
  if(!q.exec("SELECT EXISTS(SELECT 1 FROM capcodes WHERE active=1 AND pager_enabled=1)")||!q.next()){result.error=q.lastError().text();return result;}
  if(!q.value(0).toBool()||audio.isEmpty())return result;
  QStorageInfo storage(audio);
  result.eligible=storage.isValid()&&storage.isReady()&&storage.bytesAvailable()>16LL*1024*1024&&QFileInfo(audio).isWritable();
  return result;
 };
 auto display=[this](const Status& result){
  bool wav=result.eligible&&pagerWorker_&&pagerWorker_->isRunning();
  presentationState_->setToolTip("Emplacement SQLite : "+QFileInfo(db_.databaseName()).absolutePath()+"\nWAV/JSON : génération locale pour les capcodes actifs configurés ; aucun transport distant actif.");
  presentationState_->setText(QString("SQLite : %1   |   TXT : %2 / %3   |   WAV : %4   |   JSON : %4   |   Voix : %5").arg(result.error.isEmpty()?"OK":"ERREUR",generalCopy_->isChecked()?"ON":"OFF",selectedLogging_->isChecked()?"ON":"OFF",wav?"ON":"OFF",speechSettings_.enabled?"ON":"OFF"));
 };
 if(testStorage_&&!asyncHistory_){display(read(db_));return;}
 presentationReading_=true;
 auto watcher=new QFutureWatcher<Status>(this);
 connect(watcher,&QFutureWatcher<Status>::finished,this,[this,watcher,display]{presentationReading_=false;display(watcher->result());watcher->deleteLater();});
 watcher->setFuture(QtConcurrent::run([file=db_.databaseName(),read]{return readHistoryDatabase<Status>(file,read);}));
}

void Window::resizeEvent(QResizeEvent* event){QMainWindow::resizeEvent(event);if(presentationState_)adaptPresentation();}
void Window::adaptPresentation(){
 bool compact=width()<1150;auto toolbar=findChild<QToolBar*>();if(!toolbar)return;
 frequencyDisplay_->setMinimumWidth(205);
 toolbar->setStyleSheet(compact?"QToolBar{spacing:2px}":"");qualityBar_->setFixedWidth(compact?80:180);for(auto action:toolbar->actions()){if(auto button=qobject_cast<QToolButton*>(toolbar->widgetForAction(action))){button->setMinimumSize(compact?30:38,34);if(action==voiceAction_)button->setToolButtonStyle(compact?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);}}
 frequencyDisplay_->setStyleSheet(QString("font-size:%1px;font-weight:600;background:transparent").arg(compact?22:24));status_->setMaximumWidth(compact?160:400);if(auto location=findChild<QLabel*>("storageLocation")){location->setMaximumWidth(compact?110:230);location->setVisible(width()>=900);}presentationState_->setStyleSheet(compact?"font-size:11px;padding:2px":"font-size:12px;padding:5px");
}
