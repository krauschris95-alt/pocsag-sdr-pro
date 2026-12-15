# POCSAG SDR Mobile + connexion personnelle (LAB, non qualifié production)

## Périmètre
Version Windows de base 0.1.19, branche isolée. Aucun changement de démodulation,
décodage, récepteur, spectre, table existante, spool durable, conventions TXT,
journal, voix, Pager ni PrivateRadio. Le seul hook de stockage arrête le nouveau
service avant une migration existante. Le serveur lit SQLite dans son propre
thread avec une connexion en lecture seule et ne corrige ni ne migre les données.
Tests exclusivement synthétiques. Le dépôt est public : aucune clé ou donnée
radio réelle ne doit y être déposée.

## Serveur Windows
Menu **Connexion personnelle → Serveur distant Android / PC…**. Désactivé au
démarrage par défaut, activé manuellement avec les capcodes dont le partage est autorisé
(liste distincte des capcodes favoris Windows, pas de joker), un port local et une
clé aléatoire permanente protégée par DPAPI sous Windows, non écrite
en clair. Le propriétaire peut activer explicitement le redémarrage automatique.
Le bouton Désactiver coupe le serveur et désactive la réactivation automatique ;
Renouveler la clé invalide l’ancienne. La clé doit rester personnelle.

Le listener est volontairement lié à 127.0.0.1 seulement. Un proxy HTTPS **privé**
déjà contrôlé par le propriétaire doit être configuré séparément, avec restriction
d'accès aux seuls appareils autorisés et transfert de la route
/pocsag/v1/messages vers 127.0.0.1:18765 (ou port choisi). Ne pas exposer le port
local au réseau et ne pas désactiver la vérification TLS du client. Aucune
configuration Caddy, Tailscale, DuckDNS ni pare-feu existante n'est modifiée.
Le relais SDR existant transporte des IQ et n’est pas utilisé pour les messages :
la route POCSAG est distincte du chemin /sdr et du service PrivateRadio.
Le choix du nom HTTPS et du proxy se fera au moment de la validation sur le PC.
Les données sont accessibles uniquement lorsqu'elles sont autorisées à être
partagées ; l'onglet « Toute la Belgique » signifie tous les messages lisibles
du périmètre exporté, et non une garantie de couverture nationale.

## Protocole v1
GET /pocsag/v1/messages, Authorization: Bearer <clé> ; HTTPS côté clients.
Aucun POST, aucun contrôle du SDR, aucun accès brut/IQ. JSON:
`{"schema":1,"messages":[{"id":"123","timestamp":"2026-01-01T10:00:00+01:00","frequency":169626000,"ric":11,"type":"ALPHA","text":"DEMO"}],"next":"123","oldest":"123","more":false}`.
Sans curseur : dernière page de 50 maximum, croissante ; ?after=123 : nouvelles
lignes croissantes ; ?before=123 : page antérieure croissante. Les IDs sont des
chaînes entières. Pas de pagination par offset, aucun message tronqué. Les
résultats se limitent à ALPHA/NUMERIC complets non vides et au périmètre explicite.
Les pages sont bornées par nombre et octets, erreurs explicites si une ligne
dépasse le plafond. 401 si clé absente/incorrecte, 503 si base indisponible.
Cache HTTP désactivé ; pas de journalisation du contenu ou des clés.

## Client Windows
Le menu « Lire un serveur personnel distant » ouvre un lecteur indépendant sans SDR local : adresse HTTPS, clé personnelle permanente, filtre local et deux onglets. Aucune modification du tableau de réception existant ni de ses capcodes.

## Android
Application native distincte org.pocsag.mobile, version LAB 0.1.0.
Android 8+ prévu ; cible Android 35. Deux onglets, couleurs bleu glacier sombre et
texte multiligne sans ellipses, date/heure de Bruxelles, capcode, alias local.
Les capcodes et couleurs s'enregistrent uniquement sur le GSM, le jeton est
protégé par Android Keystore. Consultation des dernières pages + chargement
d'historique, reconnexion lors de la consultation, cache mémoire de 1000 lignes
(aucune suppression sur le PC). Les captures d'écran sont bloquées pour protéger
le contenu. Ce LAB fonctionne lorsque l'application est visible ; service en
arrière-plan, notifications et lecture vocale restent à qualifier/implémenter.
Pas de données simulées intégrées dans l'app ; les tests emploient des fixtures
inventées. Aucune APK de production n'est publiée par le workflow LAB.

## Mise à jour en ligne
Windows : Aide → Rechercher les mises à jour en ligne ; interroge les releases
officielles GitHub (tags vX.Y.Z), propose l'installateur Windows lorsque la
version est plus récente, en précisant si préversion. Android : Paramètres →
Rechercher les mises à jour en ligne, tags mobile-vX.Y.Z et APK nommée
POCSAG-SDR-Mobile-X.Y.Z.apk. Les deux lancent le téléchargement de l’asset officiel HTTPS dans le navigateur après
confirmation. Ni remplacement de fichiers en cours d'exécution ni installation
automatique. Avant une publication de production, prévoir signature Windows et
une clé APK de publication stable, détenue par le propriétaire. Une APK debug
du LAB n'est pas une version de production et sa signature peut différer.

## Qualification prévue
- CI Windows existante + test distant lecture seule : authentification, exclusion
  de capcodes non autorisés, texte long avec saut de ligne, pagination, données
  partielles et TONE exclus, aucun changement de base.
- CI Android : compilation, tests unitaires du protocole, lint et APK de test ; validation sur OnePlus nécessaire.
- Test Windows réel isolé sur E: (aucun accès à D: ou PrivateRadio) avec messages
  synthétiques, charge simultanée réception/navigation, coupure réseau, reprise,
  fermeture/migration, tests HTTPS avec certificat correct et rejet incorrect.
- Le PC, les compilations Windows locales et tous les projets radio de ce logiciel
  doivent rester sur E: ; aucun déplacement de données opérationnelles.
