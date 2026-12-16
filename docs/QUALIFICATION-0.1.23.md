# POCSAG Windows 0.1.23 et Mobile 0.1.5

Qualification du 16 décembre 2026. Aucune publication officielle.

## Connexion

Le relais v3 accepte les mots de passe personnels à partir de quatre caractères Unicode. Les zéros initiaux, espaces et caractères spéciaux sont conservés. Choisir de préférence une phrase longue et unique. Les anciens PIN à quatre chiffres restent utilisables. Les clients limités à quatre chiffres doivent être mis à jour pour saisir un mot de passe libre. La v2 reste isolée des partages v3.

Sur Windows, ouvrir Connexion personnelle → Partager ce PC… et choisir le nom, le mot de passe et la reprise automatique éventuelle. Après confirmation, un partage donne accès à l'ensemble des messages lisibles et à leur historique. Les favoris sont propres à chaque appareil. Sur Android, ouvrir Paramètres → Connexion au serveur. Sur un PC client, choisir Connexion personnelle → Se connecter à un PC distant….

## Protections du relais

- Après cinq erreurs d'authentification sur un même nom, la tentative suivante est refusée dans la fenêtre de 15 minutes. Des limites complémentaires par adresse et globales s'appliquent. Les compteurs en mémoire repartent à zéro au redémarrage du relais.
- La taille de la requête JSON entière est limitée à 4 Mio + 8 Kio. Les clients ne doivent pas considérer ce seuil comme la taille disponible pour le seul mot de passe. Le relais refuse une longueur excessive déclarée dès les en-têtes et contrôle également les octets reçus en transfert segmenté. Un client qui continue à envoyer des données après un refus anticipé peut observer une fermeture de connexion.
- Les jetons aléatoires sont révocables. Aucun mot de passe, contenu radio, identifiant de session ou fichier de production ne figure dans ce rapport.

## Contrôles

- [Windows x64](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49792697516) a réussi les 27 tests. [Android](https://github.com/krauschris95-alt/pocsag-sdr-pro/actions/runs/49792697276) a été compilé sur GitHub puis signé localement. Les clients correspondent au commit 9e9523794a08f276bcc8bd8e79e857f47eda2df4.
- Les six tests locaux du relais ont réussi, y compris les refus HTTP 413 sur longueur déclarée et flux segmenté, le verrouillage, les sessions simultanées et la révocation. Commande de contrôle `node --test relay/pin.test.mjs relay/pocsag-relay.test.mjs`.
- Le relais a été sauvegardé puis actualisé avec maintien du lanceur et du catalogue vide. Contrôles HTTPS v2, v3 avec PIN et v3 avec mot de passe libre réalisés sur DNSChris, y compris rejet d'un mauvais secret et d'une session révoquée.
- Hôte Qt et code Java du client sur PC via le domaine réel avec données fictives, historique, réception en direct, texte Unicode de 5 000 lignes et révocation. Aucun test sur téléphone physique dans cette intervention.
- Exécutable Windows remplacé dans son dossier d'origine après sauvegarde. Réception à 169,625 MHz, paramètres et capcodes conservés. Le contrôle par 40 sondes de fenêtre a enregistré 0,548 ms en moyenne et 8,613 ms au maximum. Cette mesure ponctuelle ne représente pas une garantie de fonctionnement continu.

## Empreintes SHA-256

| Composant | Empreinte |
| --- | --- |
| Windows 0.1.23 EXE extrait | e372570d4071ebaa0cd99ede23c012004e8212634ab1b84aec85691d39460a24 |
| Relais du serveur | 53e82f53d7c6b7855ecfa8aea67dc09c8c32bf3ad0b01bd1f2b8b2536c0aef3b |
| Android 0.1.5 APK | 26939a58507f427e559f7ba5d5895dd07e3eff388b4d83dc82e56c96258862fe |
