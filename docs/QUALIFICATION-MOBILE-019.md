# Android 0.1.9, code 10 — qualification du 18 décembre 2026

Le lecteur attend un premier curseur puis vérifie la lecture suivante avant le vert. Une seule requête à la fois dans la vue, 300 ms entre succès sans retard à résorber. La fréquence provient de la dernière ligne connue. Elle peut manquer en l’absence de données ou différer de l’accord instantané du récepteur. Les anciens clients restent compatibles. L’extension headOnly du relais v3 est en essai local. Sans cette extension le premier lot historique arrive encore sur le téléphone pour établir le curseur, puis est écarté sans restitution. Avec l’extension seuls le curseur et la fréquence sont transmis à l’ouverture. Aucun changement de Windows ni de la production.

## Résultats

- 11 tests Java et 7 tests Node réussis. Lancer node --test relay/direct.test.mjs relay/pin.test.mjs relay/pocsag-relay.test.mjs sur la boucle locale.
- Banc isolé Qt sous Windows, HTTPS DNSChris et classes Java du client sur JVM. Authentification 362 ms, curseur 680 ms, lecture confirmée 1 475 ms depuis le départ. Cinq textes de 12 010 caractères intacts. Entre retour du commit et lecture Java, 676, 690, 679, 689 et 679 ms. Le relais actif ne fournit pas son horodatage interne. Ces valeurs excluent le rendu du téléphone.
- Pour reproduire le lecteur, utiliser uniquement le banc isolé, avec direct.db contenant deux lignes synthétiques de RIC 42 et 43, fréquence 100000000 et texte TEST- suivi de 12000 x et -FIN. Compiler Reader.java avec LiveCursor, RemoteApi et org.json. Lancer depuis le dossier contenant emit.py et direct.db. Fournir nom et code temporaires sur deux lignes en entrée standard.
- Mise à niveau sur un OnePlus sans désinstallation. Lors d’une ouverture, fréquence et attente visibles à 1,124 s et 3,420 s, attente terminée à 5,799 s. Autre séquence, première ligne horodatée à environ 16 s du lancement, visible au sondage à 19 s. Des lignes suivantes étaient déjà visibles au sondage lancé environ une seconde après leur horodatage. L’heure de la ligne est à la seconde, la capture prend elle-même plusieurs secondes. Aucune mesure exacte du premier pixel. Les 36 secondes signalées ne sont pas expliquées par ces seuls essais. Aucun contenu de message collecté.

## Construction isolée

Profil local hors ligne dans une copie de android, JDK 17, Gradle 8.13, plugin Android 8.13.2, compileSdk 36, targetSdk 35. Ajouter à app/build.gradle dans cette copie les deux lignes suivantes avant :app:assembleRelease --offline --max-workers=2. La signature est externe et privée.

```groovy
configurations.configureEach { resolutionStrategy.force 'org.jetbrains.kotlin:kotlin-stdlib:2.0.21','org.jetbrains.kotlinx:kotlinx-coroutines-android:1.8.1','org.jetbrains.kotlinx:kotlinx-coroutines-core:1.8.1' }
configurations.configureEach { resolutionStrategy.force 'androidx.collection:collection:1.1.0','androidx.tracing:tracing:1.2.0','androidx.annotation:annotation-experimental:1.4.1' }
```

APK SHA-256 FF66E54B12081EA8723E6F733C5969B3ED825666A31D1E3039C9BFCEA71375B6. Certificat identique à 0.1.8. Aucune mise en ligne officielle.