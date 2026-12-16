[Voir le contrôle du 16 décembre et les empreintes des fichiers actuels](QUALIFICATION-20261216.md)

# Livraison de qualification du 15 décembre 2026

**État** — Paquets produits, activation HTTPS et essais sur téléphone en attente. Aucun déploiement, aucune publication officielle. Ce bilan remplace les indications sur l’absence de clés du [rapport précédent](QUALIFICATION-PERSONAL.md). Les campagnes déjà réussies n’ont pas été répétées.

## Paquets du propriétaire

| Fichier | SHA-256 |
| --- | --- |
| POCSAG-SDR-Pro-0.1.20-windows-x64.zip | 30853877B31FBB11F22F52399BB4A78AFC6F2B862939E84601EB452ED7AEA179 |
| POCSAG-SDR-Pro-0.1.20-windows-x64-setup.exe | 5923C792DA73424C4D20AD99FCFF06019AF7758007C32EF3577E2B06B2B25DFD |
| POCSAG-SDR-Mobile-0.1.2.apk | 7E96655B1A85920BA2914C888A42ABDEE7B37DDB1FB264171FC6C2FD33FEF540 |
| POCSAG-Relais-v2.zip | AA3CA2952621E84B21C068396002FAFA96054DE52589F7430487C49DA3E51D10 |

- Windows x64, Qt 6.8.3, MinGW. Le paquet comprend le fond d’origine dans les ressources et dans le dossier des sources du ZIP local. Le menu Connexion personnelle est créé après la mise en page pour rester directement visible. Le démarrage et le fond ont été contrôlés avec un profil vierge, sans réception réelle. L’exécutable de production est resté inchangé. Les 109 fichiers extraits ont été comparés par SHA-256. L’installateur NSIS a été produit sans exécution.
- [Android de distribution](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49651075277), versionCode 3, org.pocsag.mobile, APK non débogable signé séparément après contrôle de l’archive GitHub. Les signatures APK v2 et v3 ont été vérifiées. Certificat SHA-256 `92D00FE472F9FCAE20C29E7A787CA91B507265DA5FAC67B2F2CC7F7420E5EB4A`. L’APK non signé des actions GitHub est un intermédiaire. Ne pas désinstaller une application avec des données à conserver pour contourner un refus de certificat.
- Publication manuelle. Les deux binaires portent la même clé publique RSA-3072 du propriétaire. La signature des notes avec nom, version et empreinte a été vérifiée sur l’APK signé et l’installateur final. Une altération des notes a été rejetée dans les deux cas. Il s’agit d’une signature de publication indépendante du mécanisme Authenticode. Les clés privées ne figurent ni dans les paquets ni dans GitHub. Les clients contrôlent l’auteur de la publication et la signature. Ces contrôles ne changent pas les permissions du compte GitHub.
- Relais inchangé, script de préparation autonome pour le volume système corrigé et vérifié par analyse syntaxique uniquement. Les essais réels restent bloqués par l’absence de route HTTPS active (404), l’absence de téléphone détecté, et l’autorisation requise avant toute modification des services. Aucune validation Wi-Fi, 4G, 5G ou écran éteint. Aucune installation de mise à jour en conditions réelles. Voir [le guide et le retour arrière](PERSONAL-MOBILE-LAB.md).

## Installation isolée

Extraire le ZIP Windows dans un dossier neuf sur un autre PC. Lancer POCSAG-SDR-Pro.exe. Ne pas lancer l’installateur sur le PC de réception existant. Les identifiants, les réglages, les capcodes et les journaux du serveur sont exclus. Sur un téléphone d’essai, utiliser l’APK signé et comparer le certificat. La connexion personnelle exige le relais central actif. Ne pas démarrer le relais depuis le support amovible. Ne pas modifier le proxy existant sans validation et accord explicites.
