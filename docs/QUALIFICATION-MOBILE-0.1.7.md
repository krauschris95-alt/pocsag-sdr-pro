# POCSAG SDR Mobile 0.1.7

Installer POCSAG-SDR-Mobile-0.1.7.apk en choisissant « Mettre à jour » sans désinstaller l’application. Conserver les données de l’application et la clé Android Keystore. Aucune publication officielle effectuée.

## Mes capcodes

Les messages des capcodes enregistrés sont conservés dans le stockage privé du GSM, y compris si leur affichage est désactivé. L’onglet affiche les capcodes actifs du PC configuré. Le menu ⋮ donne accès aux pages locales de 80 messages, aux pages plus récentes et au retour au direct. Le cache général de 1 000 messages reste indépendant.

Laisser l’application ouverte et connectée au PC pour la récupération des pages antérieures autorisées, par lots de 50 au maximum. Le rattrapage peut prendre du temps sur une grande base. Les positions de lecture sont sauvegardées avec les messages. Les notifications ne sont pas rejouées par cette récupération. Le service d’alertes conserve les nouvelles pages qu’il reçoit quand il est actif.

- Appuyer longuement pour supprimer un message ou commencer une sélection. Toucher les autres lignes puis choisir ⋮ et « Supprimer la sélection ».
- « Supprimer tout sur ce GSM » concerne tout l’historique local déjà enregistré du PC courant, y compris les capcodes désactivés. Une confirmation est requise.
- Le texte est retiré de la base locale et le couple nom du PC et identifiant du message reste marqué pour bloquer sa réimportation. Aucune commande de suppression n’est envoyée au serveur. Un message jamais enregistré peut encore arriver au cours du rattrapage.
- Le texte, l’heure et la fréquence sont chiffrés en AES-GCM. Les identifiants de tri, le nom du PC et le capcode sont des métadonnées locales. L’archive ne comporte aucune suppression automatique. Sa capacité dépend du stockage disponible. Désinstaller, vider les données ou perdre la clé locale peut rendre l’historique irrécupérable. Conserver le même nom de PC pour retrouver la même archive.

Le pager est cadré en conservant les proportions de la photo originale. Le ciel de cette photo est prolongé dans l’espace restant. Le fond est indépendant de la liste et reste fixe.

## Qualification

- Compilation GitHub Actions 49821670916, commit 0171c3a5cd6cd4311e00422892acc88576bdd1f9. Tests JVM et lint réussis.
- Émulateur Android 16 isolé. Import synthétique de 10 050 messages suivis puis de 10 100 messages de capcodes non suivis. Après trois suppressions, contrôle des compteurs et déchiffrement des extrémités de l’historique après fermeture, réouverture et redémarrage hors ligne. Réinsertion des pages supprimées refusée. Suppression totale vérifiée sur un second PC fictif.
- Installation par-dessus le banc avec une clé de test spécifique. Code DEX identique à la livraison. Suppression de deux messages par sélection, navigation et suppression individuelle par appui long. Contrôle après mise à niveau de 10 044 messages conservés, six suppressions, aucune réapparition sur les pages rejouées.
- Second émulateur avec les véritables APK signés 0.1.6 puis 0.1.7, même date de première installation et alias conservé. Captures en 900 × 1600, 900 × 1800, 900 × 2100 et 1800 × 900. Aucun téléphone physique ni rattrapage sur des messages de production.
- SHA-256 de l’APK signé v2 et v3, versionCode 8, org.pocsag.mobile

`baadbe8beb12abd48ee77bb52cb3ffb40457424995357dd8d69a1b3d9de59c7a`