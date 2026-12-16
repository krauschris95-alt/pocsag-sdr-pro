#pragma once
#include <QObject>
#include <QThread>
#include <QSet>
#include <QJsonObject>
#include <QByteArray>
#include <QString>

// Read-only, opt-in. The HTTP listener is *only* reachable on IPv4 loopback.
// TLS termination and peer authorization belong to the owner's private HTTPS proxy.
class RemoteFeed : public QObject {
 Q_OBJECT
public:
 explicit RemoteFeed(QObject* parent=nullptr);
 ~RemoteFeed() override;
 void start(QString database, quint16 port, QSet<int> allowed, QByteArray token);
 void stop();
 bool requested() const { return thread_ != nullptr; }
signals:
 void stateChanged(bool listening, QString status);
private:
 QThread* thread_=nullptr;
 QObject* worker_=nullptr;
 quint64 generation_=0;
};
struct RemoteFeedPage {
 int status=503;
 QJsonObject body;
};
// Exported to synthetic-data tests. No write operation or raw payload export.
RemoteFeedPage readRemotePage(const QString& database, const QSet<int>& allowed,
                          const QString& after, const QString& before, bool fullStream=false);
