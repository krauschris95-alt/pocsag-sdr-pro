# Android 0.1.8 et diagnostic DNSChris du 16 décembre 2026

Point intermédiaire. Heures de Paris. Aucun changement de production, aucune publication officielle, aucun test de coupure.

## Direct Android

Le premier échange réussi fixe le dernier identifiant connu. La page initiale est écartée pour l’affichage direct, le stockage et les notifications. En cas d’erreur de transport, de changement de réseau, de retour de l’écran au premier plan ou de suspension prolongée du poller, une nouvelle limite est établie. Les requêtes d’une ancienne connexion sont invalidées. Les messages antérieurs à cette limite, y compris ceux reçus sur le PC pendant l’interruption, restent sur le PC. Une coupure très brève sans événement Android ni erreur réseau peut rester invisible au client.

Le rattrapage automatique de la version 0.1.7 est retiré. La consultation volontaire des pages plus anciennes dans le flux général reste possible sans copie automatique dans les favoris. La base chiffrée, les suppressions locales et les préférences sont conservées. Les anciens messages déjà enregistrés restent disponibles dans Mes capcodes. L’ancienne table de progression n’est plus lue. La première lecture est nécessaire avec le protocole actuel, qui ne fournit pas de point de départ séparé du contenu de la page.

Tests JVM sur les premières pages non vides et vides, les pages multiples, la reconnexion, les retours tardifs, la suspension et les doublons. Compilation et lint réussis. Mise à niveau sans désinstallation de 0.1.7 vers 0.1.8 sur Android 16 émulé, versionCode 9, premier horodatage d’installation et capcode fictif conservés. Aucun destinataire réel. Essais de coupure par simulation, sans essai physique Wi-Fi/4G sur le téléphone. Compilation GitHub Actions 49831970084, commit a90ae4bc4c2666db1ecf6e841ce6b7999ee4cd24.

SHA-256 de l’APK signé avec le certificat Android permanent, signatures v2 et v3

`962f134c1fb3961a8af09da5140f29770e779cb38de2ed6105c0d08696719a2b`

## Incident signalé de 15 h 30 à 16 h 15 en Wi-Fi et en 4G

Cause indéterminée. La mesure instrumentée a commencé après l’intervalle. Les logiciels partagent une entrée HTTPS, une IPv4 publique et un même hôte. Les trois services en arrière-plan répondent sur des ports distincts. Un incident sur un composant commun reste plausible. Les mesures ne justifient pas de modifier Caddy, les certificats, les limites ou les délais.

- Les PID de Caddy et des trois services observés datent d’avant l’incident. Des connexions TCP ouvertes avant l’intervalle étaient toujours établies après celui-ci. Une connexion ouverte ne garantit pas la livraison de données applicatives.
- Entre 15 h 25 et 16 h 20, aucun événement de perte de liaison Ethernet, de réinitialisation de stockage ou d’erreur Schannel trouvé dans les journaux Windows consultés. À 15 h 47 min 10 s, l’événement réseau 4004 indique un changement de nom d’hôte sans changement de connectivité. L’activité du journal de réception local couvre chacun des segments de dix minutes de la fenêtre. Elle ne prouve pas une réception sans pertes.
- Le disque défectueux identifié auparavant a produit de nombreuses erreurs de bloc et des réinitialisations du contrôleur au cours des 72 heures précédentes. Les dernières observées le 16 au matin précèdent la panne signalée. Ne pas attribuer l’incident à ce disque sans corrélation.
- La configuration active a été consultée en lecture seule. Pas de journal d’accès HTTP explicite repéré dans cette configuration. Le relevé détaillé des sorties protégées sur le créneau est incomplet. Les journaux opérationnels Windows DNS Client et Task Scheduler étaient désactivés. Le passage exact des requêtes en échec et les trames WebSocket historiques ne sont donc pas établis.
- Tâche IPv4 Cloudflare configurée toutes les cinq minutes, résultat de la dernière exécution inspectée égal à zéro. 54 mentions positives et aucun motif d’échec détecté dans le premier relevé de 162 lignes. Les deux enregistrements A sont cohérents avec l’IPv4 de sortie lors des mesures. Aucun changement d’adresse Proximus observé pendant ces contrôles. Le temps de propagation après une bascule réelle reste inconnu.

## Mesures simultanées initiales

13 séries de 16 h 19 min 08 s à 16 h 31 min 08 s, une par minute. Les 20 contrôles par série ont donné les résultats attendus. Mesures initiées par le serveur lui-même. Pas de point de mesure indépendant en 4G. Des incidents brefs peuvent survenir entre deux relevés.

| Sonde par le domaine public | Réponse attendue | Médiane de la sonde | Maximum |
| --- | --- | ---: | ---: |
| PrivateRadio, informations serveur | 200 | 365,5 ms | 512,6 ms |
| SDR, point protégé sans identifiant | 403 | 288,0 ms | 446,6 ms |
| POCSAG, capacités du protocole 3 | 200 | 250,0 ms | 433,0 ms |

Les temps incluent l’exécution de la sonde, la concurrence locale et, pour PrivateRadio et POCSAG, une deuxième requête sur la même connexion. Les deux services ont accepté la réutilisation 13 fois sur 13. Quatre séries complémentaires de requêtes HTTP/1.1 en parallèle ont donné de 17,6 à 46,7 ms. Deux séries HTTP/2 ont obtenu les mêmes statuts. Ne pas confondre ces temps avec la latence des messages ou de la voix.

TLS 1.3 vérifié pour les deux noms. Les certificats présentés expirent les 12 et 13 mars 2027 pour SDR et PrivateRadio respectivement. Le 403 du SDR est identique en accès direct et via Caddy, comme dans un relevé antérieur. Il confirme une réponse du relais protégé, sans valider une session authentifiée. Les connexions TCP persistantes sont comptées séparément. Une déconnexion WebSocket, son code de fermeture et sa cause exigent une trace applicative ou un client de test autorisé.

Le relais POCSAG attend jusqu’à 12 secondes la réponse du PC, le client Android attend jusqu’à 15 secondes en lecture et le relais expire un hôte après 25 secondes sans renouvellement. Ce mécanisme peut provoquer une indisponibilité propre à POCSAG. Le code Windows utilise un fil dédié pour le partage. La réception locale et le décodeur sont surveillés séparément. Aucune panne Internet réelle n’a été provoquée.

Au moins 4 952 Mio de mémoire disponible dans les premières séries. Sur les 13 relevés Windows complémentaires à partir de 16 h 24, CPU maximal de 62 % pendant les essais, aucune file disque observée sur les deux volumes de production, jusqu’à trois retransmissions TCP par seconde. Aucun défaut de réactivité du processus local ni absence du décodeur observés sur ces relevés. Les compteurs TCP concernent tout le PC.

## Interpréter la suite

Les contrôles temporaires sont prévus jusqu’au 17 décembre vers 16 h 19, sous réserve que la session et le PC restent actifs. Les heures de chaque tentative sont enregistrées en UTC. Les ouvertures et disparitions de connexions sont échantillonnées, sans contenu ni adresse client. Les erreurs et rétablissements sont datés au moment où ils sont observés. Les journaux bruts restent locaux.

1. Si les deux tests TCP externes par IP et la lecture de l’IP publique échouent ensemble, contrôler la liaison, le routeur et le fournisseur.
2. Si ces tests réussissent et que les réponses DNS locales, Cloudflare et le résolveur indépendant divergent, comparer avec l’IPv4 publique et le TTL.
3. Si les trois services locaux répondent mais que le test HTTPS local avec le bon nom échoue, examiner Caddy, son écoute et la chaîne TLS.
4. Si l’accès HTTPS local fonctionne mais pas les domaines publics, contrôler les enregistrements, le routage, la redirection de ports et le retour NAT depuis le réseau local.
5. Si un seul service direct échoue, étudier d’abord ses journaux. Si tout répond malgré une panne utilisateur, rapprocher une trace client externe et les éventuels codes de fermeture de session.

Avant de modifier une configuration de production, obtenir une trace concordante et une autorisation spécifique. La surveillance seule ne garantit pas l’isolation des services hébergés sur la même machine.