#include "../src/releasecheck.h"
int main(){
 const QByteArray key="n4foM0hc40axoiGVajHThCWFmUlvIIaWjBXuKJlDJEXg6t7M7NadgRdJHpJ5ISrWLLpHXO_XdZ8vth51YFlvl7geliG0ziI6ad_Upi1pB8QQNcqYARtm_c0yW9gjKvDVUClZ7v1K_ebRuIdGQAvb5VO6yFPesEbq0gFucluu6Egg-QUvtZbW9sc8sGMsvwr6-n25WyJ_3k8L6hAsEKYxhAvYwjG_KC-TKp5O6rC6dlhO3vC_iPO75HI9II-3uBRhhKvlYJlyNnHzBmSAHYSyYb84IfbfXLnD3GmFf-i0e3seIfNvLv8HcTscK6JZ0Qx6xFrKEgY8WdPH9Ip1lJCvqr8A3_GOrlKIOKKM2wXOW8xk71-r1dxAUPomTpwJmRQX0GU8p6IHkSkDeObZgLIGQi67hPknA4_lgoNXJack6CNgk35i3f9rHXi4u-66YadlD4JN7rXn5WETJYDPtJwApnYIEz3Kiqh8c6BchZI95AgAzSw-CCNZ5byA_MgQ4Xgb";
 const auto sig=QByteArray::fromBase64("Dd1oH-wD232pV75yDFyQ8nfEVNuqC1zRinn5OIS1uWTmCTsKszflYtiCpgOXdsTcYuk1kJkuVC89SWdwmTcFfTHn13mzYuG4ycoMECEnqyIPxLACT2y5gLdxW8kBnKbsIPQHl-CSkaZq5FIgQMRqaiRifwTKShqEyTKUYaW8KO2Oidhvx1eR3-7o51XkO9zgYJYs8nS3QXUpDcUp20c1ybQzSM9_tuOGFP9xg54njsMEYCGvfGcjStpYWtb_pBAWKV2aSL30qc5XaMtKnucY_cTQqh-yn3wUouxHQfD4Jl4_ABg6uOHMhcv3fpKrRYyjrXyN1NatrOvzjYsR_Emryq88FzL5OMLTeso_WIbtT1yWWjjTahD3Xyo420uc0K_VE0L5R84KKGeZLZi5pH7xuXVslRRai0ZZTnn3ofULF4lbFoPjJ-_ULT9PIdw2apvn7eRokkpN9I57hk8Wc2H7lEsmyImS_sEPtg5iCyAaENVlNrQ84De44do-b8xRYQwu",QByteArray::Base64UrlEncoding);
 ReleaseCheck::Candidate item{"0.1.20","v0.1.20","POCSAG-SDR-Pro-0.1.20-windows-x64-setup.exe","Essai",QByteArray(64,'a'),sig};
 if(!ReleaseCheck::verify(item,key)||ReleaseCheck::verify(item,{}))return 1;
 QJsonObject entry{{"tag_name",item.tag},{"body","Essai\n\nPOCSAG1 "+QString::fromLatin1(item.sha)+" "+QString::fromLatin1(sig.toBase64(QByteArray::Base64UrlEncoding))},{"assets",QJsonArray{QJsonObject{{"name",item.file}}}}};
 auto catalogue=QJsonDocument(QJsonArray{entry}).toJson();
 auto accepted=ReleaseCheck::parseCatalogue(catalogue,key);
 if(!accepted.valid||accepted.latest.version!="0.1.20")return 6;
 if(ReleaseCheck::parseCatalogue(catalogue.replace("Essai","Faux"),key).valid)return 7;
 if(!ReleaseCheck::parseCatalogue("[]",key).valid||ReleaseCheck::parseCatalogue("{}",key).valid)return 8;
 item.notes="Autre";if(ReleaseCheck::verify(item,key))return 2;
 item.notes="Essai";item.sha[1]='0';if(ReleaseCheck::verify(item,key))return 3;
 item.sha[1]='a';item.tag="v0.1.21";if(ReleaseCheck::verify(item,key))return 4;
 item.tag="v0.1.20";item.signature[0]^=1;if(ReleaseCheck::verify(item,key))return 5;
 return 0;
}
