#pragma once
#include <QObject>
#include <QMap>
#include <QString>
#include <QByteArray>
#include <QUrl>
#include <QThread>
#include <QSet>
#include <QNetworkRequest>
namespace personal {
QUrl relayOrigin();
bool validName(const QString& name);
bool validCode(const QString& code);
bool validHex(const QByteArray& value);
QByteArray randomKey();
QByteArray hash(const QByteArray& key);
QByteArray derive(const QString& code,const QByteArray& id);
QNetworkRequest request(const QUrl& origin,const QString& path,const QByteArray& key={});
}
class PersonalRelayHost : public QObject {
 Q_OBJECT
public:
 explicit PersonalRelayHost(QObject* parent=nullptr);
 ~PersonalRelayHost() override;
 void start(QString database,QSet<int> allowed,QString name,QString code,QByteArray owner);
 void stop();
 QMap<QString,QString> devices()const{return devices_;}
signals:
 void disconnectReader(QString id);
 void devicesChanged();
 void stateChanged(bool active,QString status);
private:
 QMap<QString,QString> devices_;
 QThread* thread_=nullptr;
 quint64 revision_=0;
 qint64 lastEpoch_=0;
 QUrl origin_;
 QByteArray owner_,generation_;
};
