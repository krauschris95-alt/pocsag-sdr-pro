# Diagnostic du 16 décembre 2026

Point intermédiaire à 16 h 54, heure de Belgique (UTC+1). Aucun changement de production. Les sondes partent du serveur et ne reproduisent pas le trajet Wi-Fi ou mobile d’un téléphone.

## Créneau signalé de 16 h 47 à 16 h 48 incluses

- Le lecteur Android a quitté puis repris la lecture à quatre reprises. Les pauses ont commencé à 16 h 47 min 17,911 s, 16 h 47 min 48,671 s, 16 h 48 min 23,707 s et 16 h 48 min 54,420 s. Durées respectives de 1 392, 1 173, 1 074 et 1 021 ms. Aucune perte réseau explicite dans ce créneau.
- Trois pauses ultérieures vers 16 h 49 min 24 s, 16 h 49 min 55 s et 16 h 50 min 26 s correspondent à des passages de Media3 en tampon pendant 1 105, 982 et 1 109 ms. Ces mesures ne permettent pas de conclure à une perte de parole.
- Juste avant, la demande de prise de parole de 16 h 46 min 54 s a attendu 1 727 ms avant accord, contre 117, 7 et 45 ms précédemment. Envoi terminé avec HTTP 202. Origine du délai indéterminée.
- Fenêtres HTTP du processus Android recalées sur le relevé UTC et son horloge monotone, de 16 h 47 min 57 s environ à 16 h 50 min 32 s. Sur 514 tentatives, 512 réponses 2xx et deux autres réponses de code indéterminé. Aucun 429, 503 ou échec IO/EOF comptabilisé. Ces compteurs ne couvrent pas les 57 premières secondes de 16 h 47.
- Sondes DNSChris du serveur à 16 h 47 min 08 s et 16 h 48 min 08 s. PrivateRadio HTTP 200, durées publiques de 298 et 481 ms. Aucune défaillance simultanée observée sur les autres sondes. Le suivi toutes les dix secondes commence à 16 h 48 min 08 s. Les 38 premiers cycles jusqu’à 16 h 54 min 18 s ont obtenu les réponses attendues en direct, via Caddy local et via le nom public. Médiane publique PrivateRadio de 62 ms. La sonde SDR reçoit le refus attendu sans authentification, elle ne valide pas une session utilisateur.
- Le suivi historique indépendant a fourni 177 cycles entre 15 h 30 et 16 h 15 incluses et 31 entre 16 h 44 et 16 h 51 incluses. Les trois chemins ont répondu 200 à chaque cycle, soit 624 réponses. Le nom historique de cette sonde diffère de DNSChris. À 15 h 46 min 31 s le téléphone avait déclaré une perte réseau, suivie d’une disponibilité 856 ms plus tard. Il s’agit d’une session antérieure.
- Aucun rechargement Caddy ni changement d’adresse publique observé à l’heure signalée. Aucun événement Windows correspondant dans les journaux accessibles et activés examinés. Les compteurs système de retransmissions TCP fluctuent, notamment à 16 h 48 min 30 s. Ils couvrent tout le serveur et ne désignent aucun flux particulier. Pas de saturation CPU visible pendant les deux pauses de 16 h 48. Les compteurs à la seconde débutent seulement à 16 h 48 min 08 s.

## Conclusion provisoire

Les pauses de lecture sont établies. Une panne HTTPS commune reste non démontrée. Une requête courte réussie ne valide pas la continuité d’un flux audio. Pour isoler la cause, comparer les intervalles entre données émises et reçues sur le même flux avec le niveau du tampon du lecteur. Aucun contenu audio ni identifiant dans ce rapport. Suivi détaillé prévu jusqu’au 17 décembre à 16 h 48 sous réserve du maintien de la session.
