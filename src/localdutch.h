#pragma once
#include <QFile>
#include <QHash>
#include <QSet>
#include <QRegularExpression>
#include <QStringList>
class LocalDutch {
 QHash<QString,QString> phrases;
 QSet<QString> starts;
 qsizetype longest=0;
public:
 struct Result { QString text; bool partial=false; };
 LocalDutch(){
    QFile f(":/nl-fr.tsv");
    if(!f.open(QIODevice::ReadOnly))return;
    while(!f.atEnd()){
        auto pair=QString::fromUtf8(f.readLine()).trimmed().split('\t');
        if(pair.size()!=2)continue;
        phrases.insert(pair[0],pair[1]);
        auto parts=pair[0].split(' ');
        starts.insert(parts.front());longest=qMax(longest,parts.size());
    }
 }
 Result translate(const QString& original)const{
    static const QRegularExpression skip(R"((?i)<0x[0-9a-f]{2}>|[\x00-\x08\x0b\x0c\x0e-\x1f\x7f\x{fffd}]|\b(?:incendie|aucun|aucune|exercice|français|secours|pompiers|blessés|véhicule|urgent à|rue de|chemin de|chez|veuillez|appel de|monsieur|madame)\b)");
    if(original.size()>16384||original.contains(skip))return {};
    static const QRegularExpression word(R"((?i)(?:https?://|www\.)\S+|[\p{L}\p{N}_’'-]+)");
    static const QSet<QString> neg={"niet","geen","nooit","zonder","noch","niets","niemand","onbevestigd","mogelijk","vermoedelijk"};
    static const QSet<QString> address={"adres","locatie","straat","laan","rue","avenue","plein","weg","boulevard","route"};
    QStringList words;
    QList<qsizetype> from,to;
    auto matches=word.globalMatch(original);
    while(matches.hasNext()){
        auto m=matches.next();words<<m.captured().toLower();from<<m.capturedStart();to<<m.capturedEnd();
    }
    bool partial=false;
    QString out;
    qsizetype tail=0;
    for(qsizetype i=0;i<words.size();){
        auto key=words[i];QString fr;qsizetype end=i;
        if(starts.contains(key)){
            QString phrase=key;
            for(qsizetype j=i;j<qMin(words.size(),i+longest);j++){
                if(j!=i){
                    if(!original.mid(to[j-1],from[j]-to[j-1]).trimmed().isEmpty())break;
                    phrase+=' '+words[j];
                }
                auto match=phrases.constFind(phrase);
                if(match!=phrases.cend()){fr=match.value();end=j;}
            }
        }
        if(fr.isEmpty()&&neg.contains(key))return {};
        if(fr.isEmpty()||(key=="brand"&&end==i&&i+1<words.size()&&words[i+1].front().isDigit())){
            if(key.size()>1&&key.front().isLetter())partial=true;
            if(address.contains(key))break;
            i++;continue;
        }
        out+=original.mid(tail,from[i]-tail)+fr;
        tail=to[end];i=end+1;
        if(address.contains(key))break;
    }
    return tail==0?Result{}:Result{out+original.mid(tail),partial};
 }
};