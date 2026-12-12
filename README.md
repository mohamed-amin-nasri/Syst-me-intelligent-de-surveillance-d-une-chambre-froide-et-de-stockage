# S.C.C.S. - Système intelligent de surveillance de la chaîne du froid

Projet PlatformIO pour simuler avec Wokwi la surveillance d'une chambre froide sur ESP32.

## Structure

- `include/config.h` : affectation des GPIO, seuils et constantes de temporisation.
- `src/sensors.cpp` : conversion asynchrone du DS18B20, lecture du DHT22, stabilisation de l'interrupteur de porte et lecture du capteur de lumière.
- `src/controller.cpp` : hystérésis du compresseur, décisions d'alarme et états du système.
- `src/alarm.cpp` : relais simulant le compresseur, voyants et signal sonore non bloquant.
- `src/display.cpp` : écran LCD I2C deux lignes, mis à jour uniquement lorsque le contenu change.
- `src/logger.cpp` et `include/logger.h` : bannière de démarrage et journalisation formatée des états et événements sur le port série.
- `src/main.cpp` : initialisation des modules et coordination périodique.

## Compiler et simuler

Ouvrez ce dossier dans VS Code avec PlatformIO. Compilez l'environnement `esp32dev`, puis ouvrez le projet dans Wokwi avec `diagram.json` et `wokwi.toml`. Le relais représente uniquement un compresseur simulé.

L'interrupteur de porte est connecté au GPIO27 configuré en `INPUT_PULLUP` : LOW signifie que la porte est ouverte. Dans le commutateur Wokwi, la poignée est censée pointer vers la droite pour indiquer une porte ouverte et vers la gauche pour une porte fermée ; vérifiez son sens pendant la simulation. La durée d'ouverture est mesurée à partir du front d'ouverture stabilisé. La ligne de données du DS18B20 est connectée au GPIO4 avec une résistance de tirage de 4,7 kΩ vers 3,3 V.

La LDR est lue sur le GPIO34. Avec le module Wokwi actuel, une valeur ADC plus faible indique une lumière détectée. Si la porte est fermée et que cette lumière persiste, un avertissement non critique apparaît en alternance sur l'écran LCD et est consigné sur le port série. Le contact normalement ouvert du relais commande une LED bleue au travers d'une résistance de 220 Ω, qui sert de charge simulant le compresseur. Vérifiez dans Wokwi que la LED s'allume uniquement lorsque le relais du compresseur est activé ; si le fonctionnement est inversé, utilisez le contact normalement fermé (NC) du relais.

## Scénarios de test initiaux

1. Maintenir la température de stockage près de 4 °C et la porte fermée : état NORMAL et compresseur arrêté.
2. Augmenter la température de stockage au-dessus de 8 °C : déclenchement de l'alarme de température critique.
3. Dépasser 6 °C, puis redescendre à 4 °C ou moins : vérifier l'hystérésis du compresseur.
4. Laisser la porte ouverte plus de 30 secondes : état DOOR_OPEN, puis alarme de dépassement du délai d'ouverture.
5. Fermer la porte et abaisser la température sous 7 °C : l'alarme s'efface si aucune autre cause de défaut n'est présente.
6. Modifier la température, la porte et la lumière pendant le fonctionnement : l'écran LCD, les voyants et la sortie série continuent de se mettre à jour.

Les six scénarios doivent encore être exécutés dans Wokwi et capturés pour le rapport final.

Pour l'éditeur Web Wokwi, lancez `python tools/export_wokwi.py`, puis importez les fichiers du dossier `wokwi-web/`. L'exporteur génère un fichier `sketch.ino` autonome à partir du code modulaire de `src/` et `include/`, ainsi que `diagram.json` et `libraries.txt`. Modifiez les fichiers sources modulaires du projet, puis relancez l'exporteur pour mettre à jour le sketch Web.

## Rapport et vérifications

Les rapports détaillés et les résultats des tests se trouvent dans le dossier local `docs/`, qui est volontairement exclu du dépôt GitHub. La compilation ESP32 et les 15 tests natifs du contrôleur réussissent. Les scénarios Wokwi, les captures d'écran, les informations sur l'étudiant/le cours et un lien public Wokwi restent à compléter avant la remise finale.
