# Qualification du 16 décembre 2026

**Relais local installé. Accès distant non activé.** La tâche indépendante POCSAG-Relais démarre au démarrage du PC avec le compte intégré Service local, identifié par S-1-5-19. Son processus Node.js fonctionne en session 0 et écoute uniquement sur 127.0.0.1:18446. Le démarrage après un redémarrage matériel n’a pas été provoqué. Aucun autre service n’a été remplacé. Aucun secret, fichier de configuration du proxy ou message réel n’est joint.

## Vérifications du serveur

- Avant intervention, le port 18446 était libre. Le compte en anglais ne se résolvait pas sur Windows en français. L’enregistrement a été repris avec le nom localisé obtenu depuis le SID. Le module en service est identique à la version qualifiée. Le script corrigé de la nouvelle archive a été analysé sans réinstaller le service.
- Le contrôle local des capacités a retourné le protocole 2, l’authentification personnelle et le fonctionnement en mémoire. Un hôte de qualification temporaire a partagé un seul message synthétique avec un lecteur de test en boucle locale. Fermeture de cette session et disparition du nom contrôlées. Ni le téléphone ni le client Windows réel n’ont participé à cette transaction.
- Caddy, les processus Node préexistants, le récepteur Windows et son décodeur ont conservé leurs identifiants et répondaient après l’opération. Les ports 80, 443, 2019 et 18445 sont restés associés aux mêmes processus. Sur les services Windows, 114 étaient démarrés avant et 112 après. BITS, gpsvc et sppsvc se sont arrêtés avec un code nul et NetSetupSvc a démarré. Aucun événement de niveau erreur, critique ou avertissement du gestionnaire de services relevé dans l’intervalle. Ce relevé ne certifie pas les fonctions métier.
- Réponses HTTPS avant et après identiques. La route SDR protégée renvoie 403 sans identifiants, les racines des deux sites de communication renvoient 404 et la route publique de capacités POCSAG renvoie 404. Ces réponses ne prouvent pas la réussite de connexions authentifiées.
- Sauvegarde chiffrée de la configuration JSON active depuis l’API de boucle locale. Déchiffrement de contrôle et empreinte identique. Un candidat en mémoire limité au nom d’hôte demandé et au chemin /pocsag/* restitue les règles initiales après retrait de cette seule règle. Le stockage de Caddy réside sur un volume exclu. Aucun accès direct à ce volume, aucun changement de configuration, aucun rechargement. La sauvegarde du fichier de démarrage et la validation native de la configuration restent indispensables avant activation.
- Aucun incident attribué au relais. Aucun retour arrière effectué. En cas d’anomalie, arrêter la tâche dédiée et désactiver son déclenchement uniquement, conserver les fichiers. Si une future activation du proxy échoue, restaurer sa sauvegarde validée, contrôler l’empreinte et les services avant de poursuivre.

## Versions et empreintes SHA-256 vérifiées

| Élément | Empreinte |
|---|---|
| POCSAG-SDR-Pro-0.1.20-windows-x64.zip | 30853877B31FBB11F22F52399BB4A78AFC6F2B862939E84601EB452ED7AEA179 |
| POCSAG-SDR-Pro-0.1.20-windows-x64-setup.exe | 5923C792DA73424C4D20AD99FCFF06019AF7758007C32EF3577E2B06B2B25DFD |
| POCSAG-SDR-Mobile-0.1.2.apk, versionCode 3 | 7E96655B1A85920BA2914C888A42ABDEE7B37DDB1FB264171FC6C2FD33FEF540 |
| Certificat de signature APK | 92D00FE472F9FCAE20C29E7A787CA91B507265DA5FAC67B2F2CC7F7420E5EB4A |
| POCSAG-Relais-v2-20261216.zip | 8BD65574D7EFD0EDA81BD5F04710A74A70117CD64BD60A3D1F37C2E1415F4628 |
| pocsag-relay.mjs installé | 305345F2114CD13A88AEFA9DB6C633F0F02401D2E3E66861FFDEC61C41705019 |

Les signatures de publication RSA-3072 des deux paquets ont été vérifiées hors ligne sur les versions, noms, notes et octets définitifs avec la clé publique. Aucune publication GitHub ou OTA. La détection et l’installation depuis une publication officielle n’ont donc pas été testées en conditions réelles.

## Conservation des données

Sur un profil de test séparé, ouverture avec le binaire 0.1.19 correspondant à la production, ajout de paramètres fictifs, puis ouverture avec le binaire du ZIP 0.1.20. Les 39 paires section/clé et valeur sont identiques, bien que l’ordre des sections INI ait changé. Capcode, alias, couleur, activation et texte intégral de 12 000 caractères conservés. Contrôle d’intégrité SQLite réussi. Ce scénario ne teste pas l’installateur NSIS ni la migration sur téléphone. Le binaire de production sur le PC serveur conserve son empreinte précédente.

## Vérification de bout en bout à effectuer

1. Obtenir l’autorisation relative au stockage du proxy. Vérifier la configuration de démarrage, sauvegarder et valider sa copie, prévoir le retour arrière, puis n’activer que le chemin destiné à POCSAG. Exiger un HTTP 200 et le protocole 2 sur https://sdr-relais-chris.duckdns.org/pocsag/v2/capabilities avant l’essai distant.
2. Sur un PC de test distinct, extraire le ZIP dans un nouveau dossier. Lancer POCSAG-SDR-Pro.exe, ouvrir Connexion personnelle puis Partager ce PC. Définir un nom unique, un mot de passe personnel et uniquement des capcodes synthétiques ou autorisés. Laisser le partage automatique désactivé pendant l’essai. Attendre l’état en ligne.
3. Sur un GSM de test, installer l’APK signé. Ne pas désinstaller un ancien APK debug contenant des données si son certificat est incompatible. Ouvrir Paramètres puis Connexion au serveur. Renseigner seulement le nom du PC et son mot de passe. Ne pas communiquer les identifiants au support.
4. Contrôler le contenu intégral, les deux onglets et le défilement. Créer un favori Android, activer ses notifications et la surveillance globale puis accepter la permission. Contrôler que les favoris Windows ne changent pas. Essayer Wi-Fi, données mobiles, écran éteint et reconnexion. Révoquer la session depuis Windows. Éviter les destinataires réels, la répétition de messages historiques et toute modification des paramètres du serveur de production.
5. Tests bloqués à ce stade par la route publique indisponible et l’absence de téléphone détecté. Vérifier ultérieurement aussi la mise à niveau Android avec la même clé et un versionCode supérieur.

[Historique de livraison](LIVRAISON-0.1.20.md) · [Guide des clients](PERSONAL-MOBILE-LAB.md)
