# POCSAG SDR Mobile + connexion personnelle (LAB, non qualifié production)

## Périmètre Windows inchangé
Version Windows de base 0.1.19 ; branche isolée. Aucun changement de la clé
SDR USB, des pilotes, de la réception, du décodage, du spectre, des tableaux,
des capcodes locaux, des paramètres radio, des écritures SQLite, du spool durable,
du TXT, de la voix Windows ni de PrivateRadio. Le seul hook de stockage arrête
le nouveau service avant une migration existante. Les pages sont lues en lecture
seule sur un thread indépendant. Le client distant est une fenêtre indépendante :
un PC hôte garde son SDR physique, un PC client peut consulter sans SDR local.

## Adresse commune déjà utilisée par SDR Windows/Android
https://sdr-relais-chris.duckdns.org — adresse HTTPS commune, intégrée aux
applications POCSAG. Vérification du 15/12/2026 : le serveur HTTPS répond ;
/sdr/v1/capabilities a répondu HTTP 403 et /pocsag/v2/capabilities HTTP 404.
Il faut donc encore activer la nouvelle route POCSAG sur le serveur central
existant ! Ce n'est pas un autre serveur ni un hébergement extérieur.
Le relais SDR existant transporte des IQ et doit rester intégralement intact.
Le petit service POCSAG indépendant utilise le même PC central et Caddy,
mais uniquement le chemin /pocsag/* et le port **local 18446**. Ne pas modifier
/sdr/*, le port 18445, DuckDNS, les certificats, PrivateRadio ni les autres routes.

## Activation du PC hôte
Menu **Connexion personnelle → Partager ce PC…** :
- choisir un nom unique (3–64 caractères, lettres, chiffres, - ou _) ;
- choisir un mot de passe permanent (12–128 caractères ASCII) ;
- saisir les capcodes dont le partage des messages complets est autorisé.
Ces capcodes sont indépendants des favoris du PC et de chaque GSM.
Le nom est public aux personnes à qui le propriétaire le communique ; le mot
de passe et le secret propriétaire sont gardés par DPAPI sous Windows, le relais
ne reçoit pas le mot de passe brut. L'activation démarre une connexion HTTPS
**sortante** vers le serveur commun ; aucun Node.js, Caddy ni port entrant
nécessaire sur les autres PC hôtes. Le démarrage automatique est optionnel
et désactivé par défaut. Le nom est unique parmi les hôtes en ligne,
sans distinction de casse ; le mot de passe est sensible à la casse.
Changer le code sur le PC hôte invalide les anciens accès ; les clients
doivent entrer le nouveau code. Un hôte ne peut pas usurper un nom en ligne.
Une migration de stockage ou fermeture arrête le partage ; le relais expire
automatiquement les hôtes silencieux.

## Connexion des autres utilisateurs
Dans Windows : **Connexion personnelle → Se connecter à un PC distant…**
Dans Android : Paramètres → Connexion au serveur.
Deux champs seulement pour la connexion : nom du PC hôte et mot de passe que
cet hôte a choisi. L'adresse HTTPS est commune et cachée dans l'application.
Le relais recherche le nom puis vérifiera une clé dérivée du code avec PBKDF2
SHA-256, 600 000 itérations, sel spécifique à l'identité stable de l'hôte ;
la clé d'accès n'est pas le secret propriétaire. Aucun accès en écriture et
aucune commande de fréquence ou SDR depuis le client POCSAG. Les clients
peuvent conserver leurs identifiants localement (DPAPI ou Android Keystore).

## Installation à faire sur le PC central
Uniquement sur E:, après vérification de l'état du serveur existant :
1. Examiner la tâche SDR-Relais, le Caddyfile actif et le port 18446 en lecture
   seule. Ne pas arrêter ni modifier SDR-Relais ou PrivateRadio.
2. Exécuter le script relay/Install-PocsagRelay.ps1 avec Node.js déjà installé.
   Il crée seulement E:\POCSAG-DEV\RELAIS-POCSAG et la tâche POCSAG-Relais,
   lie le service à 127.0.0.1:18446 et vérifie le protocole 2 localement.
3. Sauvegarder le Caddyfile actif et ajouter uniquement le handler fourni dans
   relay/Caddyfile.pocsag.example DANS le site HTTPS existant du relais SDR.
   Valider la configuration ; recharger seulement si elle est valide. Vérifier
   ensuite /pocsag/v2/capabilities via HTTPS et les handlers SDR/PrivateRadio
   existants. Revenir au Caddyfile sauvegardé en cas de problème. Ne pas
   ouvrir de port 18446 sur le pare-feu/box.
4. Essayer exclusivement des capcodes et messages synthétiques avant toute
   utilisation réelle. Vérifier mauvais code, deux PC, coupure, redémarrage,
   lecture longue et simultanée, maintien de la réception locale.
Le script ne modifie PAS Caddy automatiquement. Aucun déploiement n'est
déclenché par GitHub et aucun secret n'est inclus dans le dépôt public.

## Protocole HTTPS v2
GET /pocsag/v2/capabilities et /pocsag/v2/lookup?name=...
POST /pocsag/v2/<id>/host : propriétaire authentifié ; le relais transmet les
demandes de pages à l'hôte et renvoie ses réponses aux lecteurs autorisés.
POST /pocsag/v2/<id>/stop : retrait de la session propriétaire.
GET /pocsag/v2/<id>/status et /messages : authentification par code dérivé.
Le relais ne stocke aucune base ni journal de messages ; il transmet des pages
sur demande, avec attente, limites, protection contre les tentatives de
mot de passe et expiration. Les données restent dans SQLite du PC hôte.
Page historique par after/before, max 50 lignes et 4 Mio, jamais de texte tronqué.
Seuls ALPHA/NUMERIC complets non vides et les capcodes du périmètre explicitement
autorisé sont consultables ; « Toute la Belgique » signifie tous les messages
du périmètre exporté provenant du PC choisi, sans garantie de couverture nationale.

## Android 0.1.1 LAB
Deux onglets, lisibles sans spectre, texte complet multiligne, favoris locaux,
alias et couleurs. Consultation des dernières pages + chargement d'historique,
reconnexion lorsque visible ; cache mémoire 1000 lignes sans suppression sur PC.
Notification et TTS arrière-plan non inclus dans le LAB. Démo debug :
signature stable de production reste à provisionner. Les captures d'écran
sont désactivées afin de protéger les messages.

## Mise à jour en ligne — publication réservée au propriétaire
Les clients Windows/Android sont en lecture seule : vérification et téléchargement
HTTPS des publications officielles du dépôt krauschris95-alt/pocsag-sdr-pro,
jamais de fonction de téléversement ou de publication côté client.
Le workflow de publication Windows refuse les déclenchements par tout compte
autre que krauschris95-alt. Le logiciel accepte les releases de ce compte
ou du bot GitHub Actions du dépôt, et les versions plus récentes uniquement.
Garder les droits d'écriture/publication sur le dépôt réservés au propriétaire ;
GitHub reste l'autorité de publication. Cette politique n'est pas une signature
cryptographique indépendante du propriétaire. Pour une diffusion de production,
provisionner une clé APK stable et signer les exécutables ; ne pas publier le LAB.
Windows : tags vX.Y.Z, nom d'installateur officiel. Android : tags mobile-vX.Y.Z,
APK POCSAG-SDR-Mobile-X.Y.Z.apk. Les clients ouvrent le téléchargement officiel
après confirmation ; installation manuelle, pas d'arrêt du SDR automatique.

## Qualification
CI Windows existante + test distant lecture seule + vecteur PBKDF2 commun ;
CI Android compilation/lint + tests de protocole ; CI Node test relais synthétique.
Validation réelle HTTPS, réception simultanée et test sur OnePlus restent à
effectuer. Tous les essais/constructions Windows locaux exclusivement sur E:
et en environnement isolé ; ne pas lancer le LAB dans le profil Windows de
production (préférences globales existantes).
