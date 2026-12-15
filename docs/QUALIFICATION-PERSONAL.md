# Qualification POCSAG personnel — 15 décembre 2026

## Décision

Laboratoire uniquement. Aucun déploiement sur un serveur ou un téléphone réel. Aucune publication OTA. La compilation et le relais synthétique ne valident pas la chaîne radio réelle. Voir [installation, signature et retour arrière](PERSONAL-MOBILE-LAB.md).

## Base et stockage

- Point de départ vérifié dans la PR 8 : `fbd4357cc6b42a719b615bd0f795a5a566c8458f`. La comparaison avec les sources de la version réactive a montré 36 commits supplémentaires sur la branche Windows. Le travail de rapprochement reprend la base de réception `3ee0a17`, les hooks personnels et le fond de fenêtre. La branche de test n’a pas été substituée au logiciel installé.
- Sur le poste, le processus et le décodeur d’origine ont été observés en fonctionnement. Aucune manipulation des données, des curseurs, des fichiers d’alertes ou des réglages de production.
- Le journal Windows a signalé de multiples erreurs disque 7 et une réinitialisation 129 pendant la préparation locale. Clonage interrompu. Ne pas se fier au seul statut global du volume. Aucune dépendance de production créée sur ce support. Aucune copie des clés privées.
- L’adresse HTTPS de capacités demandée a renvoyé 404 avant toute intervention. Aucune intervention sur le proxy ou les services. Le passage par le domaine public n’est pas opérationnel.

## Résultats vérifiables

- [Relais Node.js](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635979243). Trois scénarios passés en mémoire et dans Actions. Mot de passe erroné, nom en conflit, deux hôtes, lecture croisée refusée, page avant/après, texte Unicode multiligne, expiration logique de l’ancienne génération, redémarrage du processus de test et déconnexion d’une session pendant une demande. Aucun message réel. Ce test redémarre le relais logiciel, pas le serveur Windows.
- [Windows à l’étape sessions](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49633947195). 26 tests sur 26 passés, dont consultation distante SQLite, réception simulée pendant navigation sur 100 000 puis 1 000 000 de lignes, reprise du writer, profils et présentation. Le premier rapprochement avait omis la définition CMake de l’origine HTTPS, rétablie avant cette passe. Les durées de test ne constituent pas une mesure de latence radio.
- [Android 0.1.2 de test](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635276371). Assemblage debug, tests JVM et lint réussis. Vérification des altérations de version, d’empreinte et de notes sur signature éphémère. La clé de signature d’application permanente n’a pas été créée. Les captures d’écran sont bloquées par le client pour protéger le contenu.
- [Windows x64, révision a76b575](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635276175). 27 tests sur 27 réussis, y compris le contrôle de signature Windows et les cas négatifs, la lecture distante SQLite et la navigation simultanée. Le ZIP interne contient notamment l’exécutable, Qt Widgets, qwindows, qsqlite, le décodeur multimon-ng et rtlsdr. Les fichiers de production et le fond personnel ne sont pas inclus. Aucun lancement du nouveau ZIP sur le PC serveur. Empreinte SHA-256 du ZIP interne `DAE1672D5CF07DA09C651F932B3F5F6D5EB3C0245EE409D45DC4A72816434D7D`. Utiliser le ZIP dans un profil de test. L'installateur porte le même nom de version que le logiciel en service.
- [Chaîne HTTPS synthétique](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49636424653). Succès sur Ubuntu dans une boucle locale TLS avec certificat temporaire, sans neutraliser la vérification TLS. Le premier téléchargement Maven avait échoué avec HTTP 429. Le scénario corrigé utilise désormais la bibliothèque JSON Android fournie par Ubuntu. Les véritables classes Qt PersonalRelayHost et readRemotePage, le code Node createRelay et RemoteApi en Java ont échangé des données synthétiques. Le lecteur a rejeté un mauvais mot de passe, lu 50 messages puis 5 en historique pendant une nouvelle écriture, ignoré un capcode non autorisé et un message incomplet, reçu sans troncature le texte Unicode multiligne (5 000 répétitions et marque finale) puis reçu un refus après déconnexion par l’hôte. Ceci ne teste ni l’interface Android, ni les pilotes Windows, ni le serveur public.
- Le ZIP Android a été vérifié en mémoire. Les rapports XML comptent six tests de protocole et un test de signature, tous réussis. L’APK extrait se trouve dans `outputs/apk/debug/app-debug.apk` et porte l’empreinte SHA-256 `3E745892B0E2C1BF803B4D1D92E55BD3A8FA3318B37C2C74BACCB9D73A4C6EEA`. L’empreinte du fichier Node `pocsag-relay.mjs` vérifié est `305345F2114CD13A88AEFA9DB6C633F0F02401D2E3E66861FFDEC61C41705019`.

## Éléments à vérifier avant toute mise en service

| Contrôle | État et résultat attendu |
|---|---|
| Support de travail | Bloqué. Un support sain et autorisé est nécessaire pour les essais locaux et la conservation des clés. |
| Serveur HTTPS | Bloqué. Confirmer l’emplacement permanent, le propriétaire du proxy et la fenêtre d’intervention. Attendre une réponse 200 du chemin de capacités et la conservation des routes existantes. |
| Windows réel | La version corrigée sur le poste n’a pas été remplacée. Tester ultérieurement avec une clé autorisée hors production, comparer les lignes, les TXT et la réactivité réseau coupé puis rétabli. |
| Android sur téléphone | Aucune interface Android/ADB détectée lors du contrôle. Essayer Wi-Fi, 4G, 5G, changement de réseau, écran éteint, arrêt et relance du service, expiration du quota, permissions refusées. Aucune alerte rétroactive. |
| Multiclient | Avec deux PC et deux téléphones d’essai, vérifier les périmètres, favoris indépendants, déconnexions, noms en conflit et redémarrage du relais réel. |
| Mises à jour | Établir la clé de publication et le certificat APK permanents hors dépôt. Tester une mise à niveau signée, une mise à jour altérée et une restauration hors production. Comparer les paramètres, les identifiants protégés, les capcodes et les historiques avant/après. Aucune publication autorisée par les tests. |
| Endurance | Aucune garantie de fonctionnement continu. Prévoir un essai prolongé avec mesure des latences et journal de charge. |

Les archives GitHub Actions sont temporaires et nécessitent généralement une session GitHub. Les versions de test portent un numéro historique côté Windows. Identifier le livrable par le commit et les empreintes, jamais par le seul titre de fenêtre.

## Archives de laboratoire

Les empreintes ci-dessous portent sur les archives externes GitHub Actions contrôlées en mémoire. Les commits postérieurs à a76b575 ne changent pas les binaires indiqués.

- [Windows x64](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635276175/artifacts/16925996405) — `1de5e0aeaaa21f8d14784bc3698aa9c02e62716c50571367c243c55ec82d9936`
- [Android debug](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635276371/artifacts/16923179116) — `8cac2ea8556d4ac6637c7ef8c98dba044e8a61e1adcc88ef7bb65f4b82cfc116`
- [Relais](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49635979243/artifacts/16925087407) — `9aa87ad34909ed34803c864967dbafa8247ecf8970c0820364b9aaeeaa832dd8`
