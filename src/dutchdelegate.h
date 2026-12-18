#pragma once
#include "localdutch.h"
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTimer>
#include <QHeaderView>
#include <QScrollBar>
#include <QStyle>
#include <QThread>
#include <QThreadPool>
#include <QPainter>
#include <QFutureWatcher>
#include <QToolTip>
#include <QHelpEvent>
#include <QCache>
#include <QtConcurrent/QtConcurrentRun>

// Only visible cells request translations. The source model is never changed.
class DutchDelegate final : public QStyledItemDelegate {
 QTableView *table;
 mutable QCache<QString,LocalDutch::Result> cache{512};
 mutable QSet<QString> pending; mutable QSet<int> resizing;
 static QThreadPool* pool(){
    static QThreadPool worker;
    static const bool configured=[](){worker.setMaxThreadCount(1);worker.setThreadPriority(QThread::LowPriority);return true;}();
    Q_UNUSED(configured);
    return &worker;
 }
 void request(const QString& text)const{
    if(text.isEmpty()||text.size()>16384||pending.size()>=64||pending.contains(text))return;
    pending.insert(text);
    auto watcher=new QFutureWatcher<LocalDutch::Result>(table);
    connect(watcher,&QFutureWatcherBase::finished,this,[this,text,watcher]{
        pending.remove(text);
        cache.insert(text,new LocalDutch::Result(watcher->result()));
        watcher->deleteLater();
        table->viewport()->update();
    });
    watcher->setFuture(QtConcurrent::run(pool(),[text]{static const LocalDutch lex;return lex.translate(text);}));
 }
public:
 explicit DutchDelegate(QTableView *v):QStyledItemDelegate(v),table(v){}
 bool helpEvent(QHelpEvent* e,QAbstractItemView* v,const QStyleOptionViewItem& o,const QModelIndex& idx)override{
    if(e->type()==QEvent::ToolTip&&table->property("nlfr").toBool()){
        QString text=idx.data().toString();
        if(auto r=cache.object(text);r&&!r->text.isEmpty()){
            QToolTip::showText(e->globalPos(),"<qt>"+text.toHtmlEscaped()+"<br/>"+
                (r->partial?"FR (partiel) : ":"FR : ")+r->text.toHtmlEscaped()+"</qt>",v);
            return true;
        }
    }
    return QStyledItemDelegate::helpEvent(e,v,o,idx);
 }
 void paint(QPainter *p,const QStyleOptionViewItem& o,const QModelIndex& idx)const override{
    if(!table->property("nlfr").toBool()){QStyledItemDelegate::paint(p,o,idx);return;}
    const QString text=idx.data().toString();
    if(text.isEmpty()){QStyledItemDelegate::paint(p,o,idx);return;}
    const bool alpha=idx.siblingAtColumn(4).data().toString()=="ALPHA";
    const auto *r=alpha?cache.object(text):nullptr;
    if(alpha&&!r)request(text);
    const QString line=r&&!r->text.isEmpty()?
        (r->partial?"FR · Traduction automatique partielle : ":"FR · Traduction automatique : ")+r->text:QString{};
    QStyleOptionViewItem opt(o);initStyleOption(&opt,idx);
    const auto font=opt.font;
    const auto fg=opt.state&QStyle::State_Selected?opt.palette.highlightedText().color():opt.palette.text().color();
    opt.text.clear();
    table->style()->drawControl(QStyle::CE_ItemViewItem,&opt,p,table);
    auto rect=o.rect.adjusted(5,2,-5,-2);
    if(rect.width()<12)return;
    const int flags=Qt::AlignLeft|Qt::AlignTop|Qt::TextWordWrap|Qt::TextWrapAnywhere;
    QFontMetrics fm(font);
    auto height=[&](const QString& s){return fm.boundingRect(QRect(0,0,rect.width(),1000000),flags,s).height()+2;};
    const int h=height(text);
    const int wanted=qMax(table->verticalHeader()->defaultSectionSize()/2,h+4+(line.isEmpty()?0:height(line)));
    if(o.rect.height()!=wanted&&!resizing.contains(idx.row())){
        int row=idx.row();resizing.insert(row);
        QTimer::singleShot(0,this,[this,row,wanted]{
            resizing.remove(row);
            if(!table->property("nlfr").toBool()||row>=table->model()->rowCount())return;
            auto bar=table->verticalScrollBar();
            const bool follow=bar->value()==bar->maximum();
            table->setRowHeight(row,wanted);
            if(follow)table->scrollToBottom();
            table->viewport()->update();
        });
    }
    p->save();p->setClipRect(rect,Qt::IntersectClip);p->setFont(font);
    p->setPen(fg);p->drawText(rect,flags,text);
    if(!line.isEmpty()){
        p->setPen(fg.lightness()>128?QColor("#63ddff"):QColor("#005480"));
        p->drawText(rect.adjusted(0,h,0,0),flags,line);
    }
    p->restore();
 }
};