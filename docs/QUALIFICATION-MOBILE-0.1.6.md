# POCSAG SDR Mobile 0.1.6

Qualification du 16 décembre 2026. APK signé hors ligne après compilation GitHub Actions 49808024687 du commit 139ddd6061d63c501e1619ea826a6fe1cc62db24. Aucune publication de la 0.1.6.

## Installer sans perdre les données

Transférer POCSAG-SDR-Mobile-0.1.6.apk sur le téléphone. Ouvrir le fichier depuis le gestionnaire de fichiers et choisir « Mettre à jour ». Autoriser ponctuellement cette source si Android le demande. Conserver l’application existante et ses données. En cas de refus, relever le message sans désinstaller ni effacer le stockage.

Contrôler le nom du PC, les capcodes et les notifications, puis ouvrir Paramètres et Rechercher les mises à jour sur DNSChris. Le catalogue ne propose que les versions strictement plus récentes et vérifiables.

## Transition

- Android 0.1.3 interroge GitHub Releases. Pour cette version, la mise à jour immédiate consiste à ouvrir directement le nouvel APK signé. Une transition facultative est préparée hors ligne. Elle exige le tag mobile-v0.1.6, le compte propriétaire attendu par le client historique, les notes signées intactes et le fichier de même nom. La version historique ignore les brouillons et préversions. La détection automatique depuis GitHub reste impossible avant publication autorisée.
- Android utilise DNSChris depuis 0.1.4. Windows 0.1.21 utilise encore GitHub Releases et requiert un installateur Windows compatible pour sa propre transition. Windows 0.1.22 à 0.1.24 utilisent DNSChris. Comparaison des sources pour les anciennes versions Windows. Ne jamais utiliser un APK pour une migration Windows.
- Les futures versions pour les clients migrés passent par le catalogue DNSChris et l’outil privé de publication. Les clés et l’outil restent hors des paquets et du dépôt client.

## Contrôles effectués

- Tests JVM, compilation et lint réussis. APK org.pocsag.mobile, versionCode 7, signatures Android v2 et v3. Les APK 0.1.3, 0.1.5 et 0.1.6 partagent le même certificat.
- Sur émulateur Android 16 isolé, installation signée 0.1.3 puis mise à jour 0.1.6 sans désinstallation. Date de première installation conservée. Le nom de PC fictif, le mot de passe masqué, le capcode et son alias sont réapparus. Essai JVM distinct de lecture et réécriture de quatre capcodes avec couleurs et préférences. Aucun GSM physique testé.
- Captures des deux onglets, des réglages, de la connexion, de la modification de capcode et des mises à jour. Essais de cadrage 900 × 1800, 720 × 1280 et 1800 × 900. Enregistrement MP4 de trois secondes créé. Le fond original a la même empreinte que alerte112.png. Le logo reste inchangé. Les captures sont autorisées par défaut, y compris dans les réglages. Vérifier les informations visibles avant de partager un enregistrement.
- Détection de la transition par le code 0.1.3 sur réponse GitHub simulée. Publication de test 0.1.6 sur serveur HTTPS de boucle locale. Téléchargement et vérification de signature et d’intégrité par le code Java. Lecture réelle du catalogue DNSChris, vérification de la 0.1.5 déjà en ligne et absence de proposition de retour arrière sur l’émulateur 0.1.6.

## Empreintes SHA-256

| Élément | Empreinte |
| --- | --- |
| APK 0.1.6 | 826a7c5f4181e0422157fea85ddd2125da9e7e9ed4c24521974e70055b7ffc93 |
| Certificat Android | 92d00fe472f9fcae20c29e7a787ca91b507265da5fac67b2f2cc7f7420e5eb4a |
