# Migration DNSChris du 16 décembre 2026

**Route DNSChris active. Qualification des appareils en cours. Aucune publication officielle.** Les paquets POCSAG sont réservés aux essais. Ne pas remplacer le poste de réception en service, exposer des données ou utiliser des comptes réels dans les essais.

## DNS, certificats et frontal HTTPS

- Les deux noms sdr.dnschris.be et privateradio.dnschris.be ont été vérifiés auprès du résolveur local et du serveur faisant autorité skip.ns.cloudflare.com. Les enregistrements A répondent avec la même IPv4. La zone annonce également bethany.ns.cloudflare.com. Aucun DNS n’a été créé ou modifié.
- Négociation TLS avec contrôle du nom et de la chaîne. Certificats Let's Encrypt valides jusqu’au 12 mars 2027 pour SDR et au 13 mars 2027 pour PrivateRadio, heure du serveur. Le renouvellement automatique existant n’a pas été modifié. Aucun renouvellement réel provoqué.
- La tâche Cloudflare SDR était prête, dernier résultat nul. Un changement effectif d’IP et le suivi automatique de l’enregistrement PrivateRadio restent à confirmer. Les observations DNS publiques ne constituent pas un audit complet du compte Cloudflare.
- Le processus et la tâche Caddy désignent le même fichier de démarrage. Copie conforme SHA-256, capture de la configuration active, contrôle de la validation native de l’original et du candidat. La comparaison de la configuration adaptée confirme pour seule différence fonctionnelle l’ajout de sdr.dnschris.be aux hôtes acceptés par /pocsag/* vers le relais indépendant. Les autres chemins restent inchangés.
- Essai isolé de cette règle avec réponse 200 et protocole 2 pour les deux noms attendus, réponse 404 pour le domaine PrivateRadio et un chemin voisin. Lecture synthétique, fermeture et disparition du nom réussies. Ce contrôle HTTP sur boucle locale ne valide pas le passage public HTTPS.
- Après accord du propriétaire, rechargement du seul ajout de domaine. Le fichier et la configuration active ont été comparés au candidat. Le contrôle public https://sdr.dnschris.be/pocsag/v2/capabilities est passé de 404 à 200 avec protocole 2, authentification personnelle et courtier en mémoire. Les neuf autres URL ont conservé leurs codes, tailles et en-têtes serveur ainsi que les empreintes des manifestes contrôlés. Les processus surveillés et les propriétaires des ports sont inchangés. Nouveau relevé conforme après les compilations. Aucun retour arrière nécessaire.
- Contrôle croisé des enregistrements A sur les deux serveurs faisant autorité et de deux mesures indépendantes de l’IPv4 publique. Les quatre réponses concordent. La vérification administrative complémentaire des tâches a été annulée ou a expiré. Le suivi automatique de PrivateRadio et le comportement lors d’un changement réel d’IP ne sont pas démontrés.

## POCSAG

- Windows 0.1.21 et Android 0.1.3, code Android 4. Origine intégrée https://sdr.dnschris.be et préfixe existant /pocsag/v2/. Les utilisateurs saisissent seulement le nom du PC et leur mot de passe. Le PC récepteur reste responsable de la clé physique. Aucun changement de décodage, de fréquence, de capcodes, d’export, de voix ou de démarrage.
- Les deux adresses intégrées historiques ont été remplacées dans CMake et Gradle. Guide et commentaire d’installation actualisés. Aucune occurrence du fournisseur historique dans le code actif de la branche, les scripts, les installateurs et les workflows. Les rapports antérieurs sont conservés.
- Code 3dcc8e5, puis ressource de fond originale et icône récupérées de la livraison 0.1.20 dans f12137b. Le premier paquet CI sans l’image est exclu de la livraison finale.
- [Android](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49746467139), [relais](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49746467041) et [essai local TLS](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49746467116) réussis. Contrôle du banc local de filtrage et du curseur sur une base fictive. Le nouvel essai du module hôte Qt et de RemoteApi Java via le domaine public DNSChris a validé l’authentification, la transmission intégrale de 12 009 caractères, l’exclusion du second capcode et l’absence de doublon après lecture du curseur. Le banc tourne sur le PC serveur. Un essai complémentaire a confirmé la disparition de la session fictive après fermeture.
- L’APK porte le même certificat que la version 0.1.2. Vérification des signatures APK v2 et v3. Les signatures de mise à jour sont testées hors ligne avec la clé publique des clients. Les clés privées et les descriptions de publication signées restent hors dépôt.
- [Les 27 tests Windows](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49748060769) sont passés. La suite automatisée teste notamment navigation, stockage, reprise et verrouillage SQLite. La réception avec une clé physique pendant le défilement et l’endurance 24 h/24 n’ont pas été mesurées pendant cette migration. Les réglages de l’installation existante et le profil actif n’ont pas été utilisés pour tester.

### Empreintes de la livraison d’essai POCSAG

Le ZIP a été contrôlé par intégrité des entrées. Le fond PNG de 3 064 546 octets est présent à l’identique dans l’exécutable. Les deux vérifications de signature de publication RSA ont accepté les données attendues et rejeté une modification. La signature de mise à jour Windows porte sur les métadonnées et le condensat du fichier. Elle ne constitue pas un certificat Authenticode.

| Fichier | SHA-256 |
|---|---|
| POCSAG-SDR-Pro-0.1.21-windows-x64.zip | `b1c5e8dfb40f10db5a709c0ab06c8cce886e08429560fee8766d22f9f2b266a8` |
| POCSAG-SDR-Pro-0.1.21-windows-x64-setup.exe | `3d203c8bf41e3f7b4ff504d3958f2ae8edc4736f06c04d77cd979f19db794b88` |
| POCSAG-SDR-Mobile-0.1.3.apk | `8e4a52dce65205a8bcba54113ba51577d21483ed242576c6c2b6176d91e89954` |

## SDR Windows Pro et Android Pro

- Sources Windows 79ea41c et Android 71aede1 contrôlées. L’adresse de connexion et les mises à jour ciblent DNSChris. Inspection des exécutables, du module Windows de mise à jour, des scripts fournis et des classes Android des paquets annoncés. Aucun ancien domaine détecté dans ces éléments. Les deux paquets ont été réutilisés sans recompilation.
- Manifestes HTTPS 200. Les signatures RSA-3072 des deux manifestes ont été vérifiées, la mutation d’un octet a été rejetée, les tailles et empreintes des fichiers correspondent. Même clé publique sur les deux manifestes. Le code SDR mémorise la clé lors de la première utilisation. Cette vérification seule ne garantit pas l’exclusivité du premier éditeur ni l’accès exclusif au compte de publication.
- Session temporaire sur DNSChris avec nom aléatoire, hôte 200, découverte et identité confirmées, deux lectures de statut authentifiées 200, fermeture 200 et disparition 404. Aucun échantillon radio réel ni pilotage. La route /sdr/v1/capabilities répond 403 en direct sur le relais et via HTTPS. La branche examinée prévoit 200. Comparer les révisions avant toute mise à niveau du relais.
- Windows 0.23.106 SHA-256 `b265671803198db3cd80d1219ef1dd367d292158d8222d6027ba2cbedeb3a366`
- Android 0.5.168-dev SHA-256 `fbf9d426d69fdf64509b59086f957f513e57f096bd6051c56d9412107635edb1`. Signature APK v2 vérifiée.

## PrivateRadio et retrait des dépendances historiques

- HTTPS /v2/info répond 200 sur les deux noms. Le nouveau domaine renvoie l’identité attendue, le protocole 2 et B3 3.0.0-reception.213, avec Pager, PTT et mises à jour annoncés. Ces indicateurs ne démontrent pas un appel ni une connexion de compte.
- Le relevé retrouve l’ancien nom dans la configuration serveur, la surveillance H24 et un contrôle d’autonomie. Les sources 213 ont encore une origine Android historique, un profil secondaire et un choix de secours dans Dispatch. Les branches GitHub disponibles ne permettent pas de substituer sans contrôle les anciennes versions à la 213. Les clés locales de profil, de chiffrement et d’historique dépendent de l’origine. Ne pas les remplacer aveuglément. Sur copies isolées de la version 213, les deux clients 214 ont été compilés. Le choix de secours a été retiré et les anciens profils officiels sont associés au domaine DNSChris pour le réseau. Les noms historiques nécessaires à la conservation des données et aux contrôles de refus restent dans le code. Les correctifs versionnés dans les deux dépôts dédiés ont été réappliqués sur des copies de référence et les 17 fichiers obtenus comparés octet par octet. Aucun déploiement sur le serveur B3.
- Dispatch Windows 214 (.NET Desktop 10 x64). Profils synthétiques relus après sauvegarde, conservation de l’enveloppe de session fictive, des préférences Pager et de la clé d’historique, refus de la mauvaise identité et validation de B3 en HTTPS. ZIP SHA-256 `578fcfc292082e8e07c16f94ed2d4e416ebe9f3467515c7f38fd486b377d9dde`.
- Android server3 3.0.38, code 214. Identifiant de paquet conservé. Essai Java de la clé locale et de la séparation des profils, absence d’ajout de profil de secours et contrôle TLS de l’identité B3 réussis. Compilation de distribution réussie, signature locale G1 requise avant installation. Aucun mot de passe transmis au dépôt.
- La tâche de mise à jour historique reste présente. Le relais SDR et la tâche Cloudflare SDR dépendent actuellement du volume amovible. Ne pas le débrancher pendant leur fonctionnement. Leur déplacement dépasse le changement de domaine. La compatibilité des anciens appareils et la relève DNS doivent être contrôlées avant le retrait des dernières dépendances.
- Aucun historique Git, sauvegarde, paramètre radio, compte, base ou export de production n’a été supprimé ou réimporté.

## Essais restant à réaliser

1. Valider chaque appareil sur le nouveau domaine. Aucun renvoi automatique vers le fournisseur historique ne doit être nécessaire. Contrôler aussi les postes qui utilisent encore les versions antérieures et les appareils hors ligne.
2. Sur un PC de test, extraire le ZIP séparément. Ouvrir Connexion personnelle puis Partager ce PC. Utiliser uniquement des données fictives. Attendre l’état en ligne. Sur un GSM de test, installer l’APK signé sans désinstaller une application contenant des données. Dans Paramètres puis Connexion au serveur, utiliser le même nom et mot de passe.
3. Vérifier les deux onglets, messages longs, préférences indépendantes, notifications personnalisées écran éteint, Wi-Fi, 4G, 5G, perte de réseau, reconnexion, révocation, mises à niveau et conservation des préférences. Vérifier séparément les flux SDR et les fonctions PrivateRadio avec des comptes et destinataires de test.
4. Confirmer tous les appareils sur DNSChris. Valider le suivi des deux adresses IP avant désactivation de l’ancien mécanisme DNS et retrait contrôlé des hôtes temporaires. Vérifier la stabilité après changement et conserver la possibilité de restauration.
