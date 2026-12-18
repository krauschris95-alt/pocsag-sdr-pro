#include "../src/localdutch.h"
#include <QElapsedTimer>
#include <QDebug>
int main(int argc,char** argv){
 if(argc!=2)return 1;
 LocalDutch engine;
 QList<QStringList> cases;
 for(auto name:{QString(":/nl-fr.tsv"),QString::fromLocal8Bit(argv[1])}){
  QFile input(name);if(!input.open(QIODevice::ReadOnly))return 2;
  while(!input.atEnd()){
   auto pair=QString::fromUtf8(input.readLine()).trimmed().split('\t');
   if(engine.translate(pair[0]).text!=pair.value(1)){qWarning()<<pair;return 3;}
   cases<<pair;
  }
 }
 if(cases.size()<379)return 4;
 QElapsedTimer timer;timer.start();
 for(int i=0;i<10000;i++){auto& p=cases[i%cases.size()];if(engine.translate(p[0]).text!=p.value(1))return 5;}
 qInfo()<<cases.size()<<"cases, 10000 translations, ms"<<timer.elapsed();
}