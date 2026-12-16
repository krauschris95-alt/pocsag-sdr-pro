# POCSAG Windows 0.1.24

Version de qualification du 16 décembre 2026. Aucune publication officielle.

## Indicateurs en haut à droite

| Couleur | Partage personnel | Version Windows |
| --- | --- | --- |
| Vert | Le relais a répondu à la requête authentifiée de cet hôte. | Dernière version Windows signée du catalogue DNSChris, y compris si elle est déjà installée. |
| Rouge | Partage arrêté, délai dépassé ou réponse refusée. | Le catalogue a répondu sans publication Windows. |
| Orange | Connexion initiale en cours. | Vérification en cours, serveur indisponible ou catalogue non vérifiable. |

Le partage reste soumis à l'activation par le propriétaire. Une case cochée ne suffit pas pour l'afficher en vert. Une réponse manquante ou invalide entraîne le passage hors ligne. Les tentatives de reconnexion sont automatiques. Le contrôle de version s'exécute en arrière-plan au démarrage puis toutes les 60 secondes. Après une erreur, il réessaie après 15 secondes. Il ne lance aucune installation. La recherche manuelle utilise le même contrôle de signature.

## Installation

- Pour un autre PC x64, choisir le ZIP extrait dans un dossier dédié ou l'installateur par utilisateur. Les deux contiennent le même exécutable. L'installateur n'est pas signé Authenticode.
- Pour une installation existante sous un chemin personnalisé, ne pas utiliser l'installateur standard pour changer de dossier. Prévoir une maintenance séparée et une sauvegarde vérifiée avant tout remplacement.
- Les paquets clients n'incluent ni l'outil de publication ni ses dossiers de travail. Ne distribuer aucun outil d'administration.

## Essais isolés

- Les trois formats ont été identifiés à partir de leur contenu même sans numéro dans le nom. Le certificat de l'APK et les empreintes des compilations Windows sont vérifiés. Un APK altéré et une tentative de retour à une version antérieure ont été refusés.
- Un catalogue de qualification HTTPS distinct a reçu les publications de test. Chaque fichier a été téléchargé et contrôlé. Un téléchargement volontairement altéré sur le banc a déclenché le rétablissement du catalogue précédent.
- Le code de mise à jour Android a détecté le passage de 0.1.4 à 0.1.5, vérifié l'APK et exclu une seconde proposition de la même version. Essai sur JVM avec les sources Java et une destination HTTPS locale de test, sans téléphone physique.
- Le banc Windows reprend le code des indicateurs, du partage Qt et de la vérification des mises à jour. Il utilise un certificat local dédié, une URL de test et des délais d'actualisation raccourcis. Le partage a traversé les états hors ligne, connexion, en ligne, panne simulée du serveur et reprise. Le second indicateur a affiché la version publiée, l'indisponibilité puis la version après rétablissement. Aucune coupure Internet réelle.
- Lors de cet essai Windows, le délai maximal entre deux passages du minuteur de 10 ms a été de 17 ms sur 332 passages, téléchargement et contrôle d'intégrité compris. Ce résultat ponctuel ne garantit pas une latence maximale en exploitation continue.

- La compilation GitHub Actions 49802372959 du commit 428ca98f6b2dcd3d014c11e8c423d8f78db844ce a réussi les 27 tests. Les deux formats 0.1.24 ont été publiés séparément sur le banc puis vérifiés par relecture HTTPS. Le client de qualification a confirmé l'empreinte de l'installateur.
- Les deux exécutables extraits ont conservé la préférence et le message témoins du profil fictif. Le contrôle d'intégrité SQLite a réussi. Le fond original est intégré à l'exécutable. Les deux indicateurs tiennent au-dessus de la flèche dans la capture Windows. Aucun essai de charge SDR réelle ni changement de l'installation en service.

## SHA-256

| Fichier | Empreinte |
| --- | --- |
| ZIP portable | 6128a61c06b9e4d8a6a5984427e87f3d11cf5a09ee2772da3ca6367b145fadea |
| Installateur x64 | 9a9c73c0bce59e0842c48cf41a83f9f3024f9e78dc8f6d86ba89595b9e5ca18c |
| POCSAG-SDR-Pro.exe dans les deux paquets | 446c7b55850e25236247d89b4c3cdb9f9e8afb0dbbfbf9326efd2e7897217a69 |
