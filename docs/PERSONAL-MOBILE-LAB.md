# POCSAG personnel — installation et retour arrière en laboratoire

Cette branche n’est pas une version de production. Elle combine les sources de réception de `3ee0a17` et le protocole de la PR 8. Consulter aussi [le rapport de qualification](QUALIFICATION-PERSONAL.md). Ne pas installer le LAB par-dessus la version qui reçoit les messages.

## Préparer Windows

1. Choisir un poste d’essai, un dossier neuf sur un support sain et un profil Windows distinct. Extraire entièrement le paquet des artefacts Windows x64, puis le ZIP qu’il contient. Conserver les DLL, le décodeur, les modules et les licences. Ne copier aucune base de production, aucun TXT, secret ou fichier de préférences.
2. Pour retrouver le fond plein écran local, utiliser le fichier d’origine `alerte112.png` dans le dossier du programme ou à la racine des sources avant CMake. SHA-256 attendu : `539A651E4A8B66D7C90334043B51EF94E782D67DC9295DED481A272AE5EB740F`. En son absence, le fond du thème reste uni. La photo privée n’est pas publiée sur GitHub.
3. Démarrer avec `POCSAG-SDR-Pro.exe --isolated-profile "X:\Essai\Profil1"`, en remplaçant X par le volume d’essai autorisé. Ce mode désactive le démarrage automatique du partage. Tester uniquement des messages synthétiques, sans clé déjà utilisée ni destinataires réels.
4. Dans **Connexion personnelle → Partager ce PC**, choisir un nom unique de 3 à 64 caractères (lettres et chiffres ASCII, tiret, soulignement), un mot de passe de 12 à 128 caractères ASCII et de 1 à 128 capcodes explicitement autorisés. Le partage est désactivé par défaut. Les paramètres du serveur sont intégrés. Le mot de passe respecte la casse. Les noms sont comparés sans tenir compte de la casse.
5. Le second PC utilise **Connexion personnelle → Se connecter à un PC distant**. Il n’a pas besoin de clé radio. La liste présente la plateforme déclarée et un identifiant de session abrégé des lecteurs vus au cours des 45 dernières secondes. Une déconnexion annule les demandes en attente dès le prochain échange de l’hôte. Pour retirer l’accès durablement, changer le mot de passe. Le relais ne fait pas d’enregistrement permanent des noms ou des révocations.

## Android

Le paquet historique de test GitHub est un APK debug. La nouvelle compilation de distribution GitHub fournit un APK non signé, à signer hors ligne. Utiliser uniquement le fichier signé de la livraison pour une nouvelle installation. Son certificat peut varier entre compilations. Le réserver à un téléphone d’essai sans données à conserver. Ne jamais le substituer à une application installée avec une autre signature. Décompresser l’artefact, ouvrir l’APK sur le téléphone et confirmer l’installation si la politique de l’appareil l’autorise.

Dans Paramètres, saisir uniquement le nom et le mot de passe du PC. Enregistrer des capcodes locaux avec alias, couleur et activation. Pour recevoir une alerte, cocher la notification de chaque capcode souhaité puis activer le bouton général et accepter la permission. Le canal Android de chaque capcode est créé à la première alerte. Le téléphone conserve ses propres favoris. L’historique est lu sur le PC hôte. Le bouton **Retour au direct** quitte la page d’historique.

La surveillance utilise un service visible de synchronisation. Elle ne démarre pas seule après redémarrage. La première page, y compris après perte de réseau, fixe un repère sans notification rétroactive. Les messages de la coupure restent consultables sur le PC, sans garantie de notification. Une restriction Android ou constructeur peut interrompre ce service. Voir [durées Android](https://developer.android.com/develop/background-work/services/fgs/timeout).

## Relais

Aucune installation permanente sur le disque défaillant ou sur un support amovible. Ne pas lancer le script historique d’installation sur le serveur actuel. Le candidat cible C:\\Program Files\\POCSAG-Relais. Ne pas l’installer sans l’accord exprès du propriétaire. Le script ne modifie pas Caddy. Pour un laboratoire isolé sur support autorisé avec Node.js 22, utiliser `node --test relay/pocsag-relay.test.mjs`, puis sur un port local libre `node relay/pocsag-relay.mjs`. Attendre HTTP 200 et le protocole 2 à `http://127.0.0.1:18446/pocsag/v2/capabilities`. Ne pas exposer ce port. Le relais garde les demandes en mémoire. Les anciens clients sans identifiant de session ne sont pas compatibles.

Une intervention HTTPS requiert l’autorisation du propriétaire, la confirmation du site réellement actif, une sauvegarde indépendante contrôlée et un créneau sans communication ni intervention. Préparer sur copie uniquement le bloc `relay/Caddyfile.pocsag.example` dans le site SDR, sans retirer le préfixe du chemin. Valider la copie avec le binaire et l’environnement du service. Ne pas recharger en cas d’erreur. Après accord, contrôler la route publique `https://sdr-relais-chris.duckdns.org/pocsag/v2/capabilities`, les autres routes et deux hôtes synthétiques. Ne pas toucher à la configuration de PrivateRadio, aux certificats, au DNS ou au port 18445. Si la configuration est sur un disque exclu, s’arrêter à la préparation.

## Signature et publication manuelle

Les actions de cette branche ne publient aucune release. Uniquement le compte `krauschris95-alt` est accepté comme auteur. Les clients refusent les brouillons, préversions et publications non vérifiables. Protéger également les droits de modification du dépôt et des variables de compilation.

1. Sur un support protégé autorisé, hors dépôt, conserver séparément une clé de signature des publications RSA-3072 PKCS#8 chiffrée, exposant 65537, et une clé Android permanente. Pour créer de nouvelles clés uniquement si aucune n’existe, utiliser des chemins neufs et des mots de passe saisis aux invites.
   ```
   openssl genpkey -algorithm RSA -aes-256-cbc -pkeyopt rsa_keygen_bits:3072 -out publication.pem
   keytool -genkeypair -keystore mobile.p12 -storetype PKCS12 -alias mobile -keyalg RSA -keysize 3072 -validity 12000
   ```
   Conserver deux sauvegardes chiffrées vérifiées. Ne jamais mettre les clés privées ou mots de passe dans le dépôt, les logs ou les artefacts.
2. Fournir temporairement la phrase secrète via un gestionnaire de secrets dans `POCSAG_SIGN_PASSWORD`. La commande `node scripts/sign-release.mjs publication.pem` affiche le module public. Vérifier que cette valeur est identique à `android/release-public.txt`, commun aux deux compilations. Les clés ont été provisionnées pour 0.1.20 et 0.1.2. Ne pas les régénérer. La première version de confiance doit être installée manuellement avec cette valeur intégrée.
3. Utiliser Qt 6.8.3, MinGW 13.1 et CMake pour Windows. Sous Android, avec JDK 17, SDK 35 et Gradle 8.9, fournir les variables de signature `POCSAG_KEYSTORE`, `POCSAG_KEY_ALIAS`, `POCSAG_STORE_PASSWORD`, `POCSAG_KEY_PASSWORD`. Depuis android, exécuter `gradle :app:testDebugUnitTest :app:lintDebug :app:assembleRelease`. Vérifier le certificat par `apksigner verify --print-certs`. Conserver l’identifiant org.pocsag.mobile, le même certificat et augmenter versionCode à chaque livraison.
4. Mettre à jour les versions du projet et de l’installateur. Signer les fichiers terminés avec les commandes suivantes en adaptant les versions. Utiliser un fichier de nouveautés UTF-8 sans BOM.
   ```
   node scripts/sign-release.mjs publication.pem v0.1.20 POCSAG-SDR-Pro-0.1.20-windows-x64-setup.exe notes.txt
   node scripts/sign-release.mjs publication.pem mobile-v0.1.3 POCSAG-SDR-Mobile-0.1.3.apk notes.txt
   ```
5. Après validation et accord explicite, le propriétaire crée manuellement une publication distincte par plateforme avec le tag indiqué, le fichier signé correspondant et la sortie intégrale comme description, sans ajouter de texte. La signature couvre version, nom, empreinte et nouveautés. Cette signature détachée ne remplace ni le certificat Android ni une éventuelle signature Authenticode.

## Retour arrière

- En laboratoire, fermer le client testé et rouvrir l’ancienne version dans son profil initial. Garder les données de test isolées. Ne pas fusionner de bases, copier un fichier SQLite ouvert sans WAL ou réimporter de TXT.
- Avant une mise à niveau réelle, prévoir sauvegarde cohérente SQLite et des réglages, vérification des empreintes et exercice de restauration hors ligne. Ne jamais réinitialiser de curseur. L’installation de test n’a aucune raison de modifier les tâches existantes.
- Pour Android, ne pas désinstaller pour contourner une incompatibilité de clé. Recompiler le code précédent avec la même signature et un versionCode supérieur après contrôle de compatibilité des données.
- Pour le relais, si une intervention est ultérieurement autorisée, arrêter seulement le nouveau composant, rétablir la configuration sauvegardée après validation, contrôler les autres applications et conserver les diagnostics. Ne pas redémarrer les autres services.
