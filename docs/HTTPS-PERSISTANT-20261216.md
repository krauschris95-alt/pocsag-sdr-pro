# Contrôle de continuité HTTPS du 16 décembre 2026

Mesure depuis le serveur de 17 h 02 min 26 s à 17 h 06 min 03 s, heure belge. Une connexion HTTP/1.1 sur TLS par service, 32 requêtes espacées de sept secondes par connexion. Les trois sockets sont restées ouvertes pendant 217 secondes, avec 31 réutilisations chacune.

| Point contrôlé | Réponses attendues | Octets retransmis côté sonde |
| --- | ---: | ---: |
| PrivateRadio | 32 sur 32 | 0 |
| SDR, refus sans authentification | 32 sur 32 | 0 |
| POCSAG | 32 sur 32 | 0 |

Mesure par socket via SIO_TCP_INFO. Le compteur TCPv4 agrégé du serveur a néanmoins atteint environ 307 segments retransmis par seconde pendant ce test. Il ne permet pas de désigner une application. Les statistiques par connexion des sessions mobiles concernées étaient désactivées et sont restées inchangées.

Au 16 décembre à 17 h 11 min 18 s, 140 cycles de sondes courtes sur les trois points publics ont obtenu les réponses attendues depuis 16 h 48 min 08 s. Aucun incident commun démontré pendant cette période. La surveillance reste en cours.

Les sondes ne reproduisent pas une écoute audio authentifiée. Les données historiques ne comprennent pas les horodatages par trame. La reproduction d’une périodicité proche de 31 secondes sur un modèle de lecture accélérée reste une hypothèse conditionnelle. La confirmation nécessite les mesures simultanées du débit émis, des arrivées, de la vitesse de lecture et du tampon.
