#include "dsp.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){QCoreApplication app(argc,argv);try{
 QString root=QString::fromUtf8(FIXTURE_DIRECTORY);QFile manifest(root+"/manifest.json");if(!manifest.open(QIODevice::ReadOnly))throw std::runtime_error("fixture manifest unavailable");
 int count=0;for(auto item:QJsonDocument::fromJson(manifest.readAll()).array()){
  auto entry=item.toObject();QFile file(root+"/"+entry["file"].toString());if(!file.open(QIODevice::ReadOnly))throw std::runtime_error("fixture unavailable");auto iq=qUncompress(file.readAll());if(iq.isEmpty())throw std::runtime_error("fixture corrupted");std::vector<pocsag::Message> messages;
  pocsag::Demodulator dsp([&](pocsag::Message m){m=pocsag::interpret(std::move(m),entry["mode"].toString().toStdString());if(m.type!="TONE"&&m.type!="DIAGNOSTIC")messages.push_back(m);});
  for(qsizetype i=0;i<iq.size();i+=16384)dsp.cu8(std::span(reinterpret_cast<const unsigned char*>(iq.constData()+i),size_t(std::min(qsizetype(16384),iq.size()-i))));dsp.finish();
  if(messages.size()!=1)throw std::runtime_error("independent fixture count mismatch");auto& m=messages[0];if(m.ric!=entry["ric"].toInt()||m.function!=entry["function"].toInt()||m.baud!=entry["baud"].toInt()||m.type!=entry["type"].toString().toStdString()||m.text!=entry["text"].toString().toStdString())throw std::runtime_error("independent fixture payload mismatch");++count;

  // Deterministic attenuation and bounded noise, not a calibrated RF sensitivity test.
  for(int variant=0;variant<2;++variant){
    auto samples=iq;
    uint32_t seed=231;
    for(qsizetype pos=0;pos<samples.size();++pos){
      seed=1664525u*seed+1013904223u;
      int noise=int(seed>>27)-16;
      int signal=variant?0:(int(static_cast<unsigned char>(samples[pos]))-128)/8;
      samples[pos]=char(128+signal+noise);
    }
    std::vector<pocsag::Message> result;
    pocsag::Demodulator noisy([&](pocsag::Message m){
      result.push_back(pocsag::interpret(std::move(m),entry["mode"].toString().toStdString()));
    });
    noisy.cu8(std::span(reinterpret_cast<const unsigned char*>(samples.constData()),size_t(samples.size())));
    noisy.finish();
    if(variant){if(!result.empty())throw std::runtime_error("noise false positive");}
    else if(result.size()!=1||result[0].text!=m.text||result[0].ric!=m.ric||result[0].baud!=m.baud||result[0].type!=m.type||result[0].function!=m.function)
      throw std::runtime_error("attenuated fixture mismatch "+entry["file"].toString().toStdString());
  }
 }std::cout<<count<<" independent IQ fixtures PASS\n";return count==6?0:1;
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
