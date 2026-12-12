# Rapport de mini-projet — S.C.C.S.

**Système de surveillance d’une chambre froide simulée**<br>
Projet ESP32 / Arduino / PlatformIO / Wokwi<br>
Version décrite : code et circuit présents dans le dépôt au moment de la rédaction<br>
Auteur·e : [À COMPLÉTER]<br>
Cours / établissement : [À COMPLÉTER]<br>
Date de remise : [À COMPLÉTER]

> Ce rapport décrit l’implémentation trouvée dans le projet. Les résultats de simulation, les captures et les liens externes restent à renseigner après vérification manuelle. Aucun résultat Wokwi n’est présumé.

## 1. Problème, objectifs et exigences fonctionnelles

Une chambre froide doit maintenir une température convenable pour les produits qu’elle contient. Une température qui s’élève, une porte laissée ouverte ou une panne de capteur doivent être visibles assez tôt pour qu’une personne puisse intervenir. Le mini-projet S.C.C.S. (surveillance d’une chambre froide) réalise cette surveillance à l’aide d’un ESP32 simulé dans Wokwi.

Le système lit la température de stockage avec un DS18B20, ainsi que la température ambiante et l’humidité avec un DHT22. Il surveille également un interrupteur de porte et une entrée analogique reliée à une LDR. Il commande un relais simulant le compresseur, un buzzer, trois voyants et un écran LCD 16×2. Les valeurs et les changements d’état sont aussi transmis sur le moniteur série.

Les exigences fonctionnelles implémentées comprennent :

- démarrer le compresseur au-dessus du seuil de scénario de 6 °C et l’arrêter à 4 °C ou moins, avec hystérésis entre les deux seuils ;
- signaler une température critique au-dessus de 8 °C et conserver cette alarme jusqu’à ce qu’une mesure valide soit strictement inférieure à 7 °C ;
- signaler une porte restée ouverte plus de 30 000 ms et lever cette cause à la fermeture ;
- distinguer les états `NORMAL`, `COOLING`, `DOOR_OPEN` et `ALARM` ;
- surveiller la validité des capteurs après leur première tentative de lecture ;
- fournir un avertissement LDR non critique lorsque la porte est fermée et que la condition de lumière définie par le seuil ADC dure plus de 5 s ;
- utiliser des temporisations non bloquantes basées sur `millis()` et l’arithmétique par soustraction des compteurs non signés.

Les valeurs de température sont des paramètres du scénario de simulation. Elles ne constituent pas des limites universelles de conservation alimentaire. La LDR et le relais dans le montage sont également des éléments de démonstration et ne remplacent pas un dispositif de sécurité ou de commande certifié.

## 2. Matériel virtuel, capteurs et câblage

Le circuit est décrit par [diagram.json](../diagram.json). La configuration Wokwi du projet se trouve dans [wokwi.toml](../wokwi.toml). Le circuit comprend une carte ESP32 DevKitC, les capteurs, un écran LCD I2C, un relais, un buzzer et des voyants. Une LED bleue avec résistance de 220 Ω est raccordée au contact normalement ouvert du relais pour rendre visible la charge simulée du compresseur.

| Élément | Broche ESP32 | Connexions et rôle dans le code |
|---|---:|---|
| DS18B20 | GPIO4 | Alimentation 3,3 V et GND; bus DQ sur GPIO4 avec résistance pull-up de 4,7 kΩ vers 3,3 V. Température de stockage de référence. |
| DHT22 | GPIO15 | Alimentation 3,3 V, GND et ligne de données sur GPIO15. Mesure d’ambiance et humidité. |
| Interrupteur coulissant | GPIO27 | Entrée configurée `INPUT_PULLUP`; le code interprète LOW comme porte ouverte. Le sens mécanique droite/gauche est à confirmer dans Wokwi. |
| Capteur LDR | GPIO34 | Sortie analogique AO sur GPIO34, alimentation 3,3 V et GND. L’entrée est interprétée selon `LIGHT_ADC_THRESHOLD`. |
| LCD 16×2 I2C | SDA GPIO21, SCL GPIO22 | Alimentation 5 V et GND; adresse configurée `0x27`. Affiche l’état et les messages. |
| Module relais | GPIO26 | Alimentation 5 V, GND et entrée IN sur GPIO26. Le logiciel associe l’état du compresseur à un niveau haut sur GPIO26. |
| Charge visible du relais | Contact COM / NO | 5 V sur COM; NO vers une résistance de 220 Ω, puis LED bleue et GND. Sert d’indicateur visuel du contact. Sa correspondance avec le compresseur doit être observée en simulation. |
| Buzzer | GPIO25 | Borne positive (2) sur GPIO25 et borne négative (1) sur GND. Motif sonore généré par `tone()` / `noTone()`. |
| LED verte | GPIO13 | GPIO13, résistance 220 Ω, LED verte puis GND. Indique l’état NORMAL selon le programme. |
| LED jaune | GPIO14 | GPIO14, résistance 220 Ω, LED jaune puis GND. Fixe en COOLING; clignotante en DOOR_OPEN. |
| LED rouge | GPIO33 | GPIO33, résistance 220 Ω, LED rouge puis GND. Indique l’état ALARM. |
| Moniteur série Wokwi | TX / RX | TX ESP32 vers RX du moniteur et RX ESP32 vers TX du moniteur. Débit configuré à 115200 bauds. |

**Schéma du circuit :** [À COMPLÉTER — insérer ici une capture d’écran nette du circuit complet dans Wokwi, avec les composants et connexions visibles; fichier prévu : `docs/captures/circuit-complet.png`].

**Emplacement des captures de scénarios :** [À COMPLÉTER — créer le dossier `docs/captures/` et y déposer les captures mentionnées dans le tableau de la section 6]. Chaque capture devrait montrer le circuit et les sorties pertinentes; joindre le LCD et le moniteur série dans l’image ou fournir des vues complémentaires.

## 3. Architecture logicielle

Le programme est séparé en modules. `setup()` et `loop()` résident dans `src/main.cpp`. Les modules échangent les données des capteurs dans `SensorData` et l’état calculé dans `SystemStatus`.

| Fichier | Responsabilité observée |
|---|---|
| `include/config.h` | Broches, adresse et dimensions LCD, seuils du scénario, délais et fréquence sonore. |
| `include/sensors.h`, `src/sensors.cpp` | Structure des mesures, démarrage et lecture asynchrone du DS18B20, lecture du DHT22, stabilisation de l’interrupteur de porte et acquisition ADC de la LDR. Les indicateurs `storageSampleReady` et `ambientSampleReady` distinguent une première tentative terminée d’une mesure valide. |
| `include/controller.h`, `src/controller.cpp` | Types `SystemState`, `AlarmCause`, `SystemStatus`; hystérésis compresseur, verrouillage des causes de température et de porte, défaut de mesure, état d’initialisation et avertissement LDR. |
| `include/alarm.h`, `src/alarm.cpp` | Pilotage du relais, des LED et du buzzer. Les phases de clignotement et de bip sont non bloquantes. |
| `include/display.h`, `src/display.cpp` | Rafraîchissement du LCD I2C, affichage d’initialisation, d’état, d’alarme et alternance du message LDR. L’humidité n’est affichée que si le DHT22 est valide; les lignes ne sont réécrites que lorsqu’elles changent. |
| `include/logger.h`, `src/logger.cpp` | Bannière, formatage des états et des relevés périodiques, journalisation du début et de la fin de l’avertissement LDR. |
| `src/main.cpp` | Initialisation des modules et coordination périodique capteurs → contrôleur → sorties → LCD → journal série. |
| `test/native/tests/test_controller/test_main.cpp` | Tests natifs de la logique du contrôleur, avec temps simulé et données capteurs de test. |
| `test/native/fakes/Arduino.h` | Façade minimale d’API Arduino utilisée par les tests natifs du contrôleur. |
| `tools/export_wokwi.py` | Export standard Python de l’ensemble `include/` et `src/`, du circuit et des bibliothèques vers un dossier Wokwi à plat. |

Au démarrage, le contrôleur expose `initializing` jusqu’à la fin des premières tentatives du DS18B20 et du DHT22. L’écran affiche `INIT...` et `src/alarm.cpp` maintient les sorties à l’arrêt pendant cette phase. La lecture de la porte est toutefois déjà effectuée. Après initialisation, la logique d’état s’exécute à chaque passage dans `loop()`.

## 4. Configuration PlatformIO et bibliothèques

Le projet cible `esp32dev`, la plateforme `espressif32` et le framework Arduino, comme défini dans [platformio.ini](../platformio.ini). Le moniteur série est réglé à 115200 bauds. Les dépendances de l’environnement ESP32 sont épinglées dans ce fichier :

| Bibliothèque | Version configurée | Usage |
|---|---:|---|
| OneWire | 2.3.8 | Bus 1-Wire du DS18B20. |
| DallasTemperature | 4.0.6 | Requêtes et conversion de température DS18B20. |
| DHT sensor library | 1.4.7 | Lecture du DHT22. |
| Adafruit Unified Sensor | 1.1.15 | Dépendance des bibliothèques Adafruit de capteurs. |
| LiquidCrystal_I2C | 1.1.4 | Commandes du LCD I2C. |

L’environnement de compilation avec avertissements est défini dans `test/platformio_warnings.ini` et ajoute `-Wall -Wextra`. Les tests natifs utilisent `test/platformio_native.ini`, le framework Unity et une compilation du contrôleur avec les faux types Arduino. Le dépôt contient des cas couvrant notamment l’hystérésis, les frontières de délai, le débordement du compteur de temps, le verrouillage d’alarme, l’initialisation et l’avertissement LDR. Le tableau de la section 6 porte sur les scénarios à observer dans Wokwi; ses résultats restent à compléter.

Le répertoire `wokwi-web/` est produit par `python tools/export_wokwi.py`. Il contient les `.cpp` et `.h` placés à plat, `diagram.json`, `libraries.txt` et un `sketch.ino` de commentaire seul; les points d’entrée `setup()` et `loop()` restent dans `main.cpp`.

## 5. Règles, seuils, temporisations et machine à états

Les seuils ci-dessous sont ceux actuellement inscrits dans `include/config.h`. Ce sont des valeurs de scénario modifiables, non des recommandations médicales, réglementaires ou industrielles.

| Règle | Valeur et comportement codés |
|---|---|
| Démarrage du compresseur | Si la mesure de stockage est valide et dépasse 6,0 °C, `compressorOn` passe à vrai. |
| Arrêt du compresseur | Si la mesure est valide et vaut 4,0 °C ou moins, `compressorOn` passe à faux. Entre 4,0 et 6,0 °C, l’état précédent est conservé. |
| Validité de température de stockage | La lecture DS18B20 est considérée plausible si elle se trouve dans l’intervalle configuré de −30 à 60 °C et n’est pas la valeur de déconnexion de la bibliothèque. Ces bornes sont des paramètres logiciels, pas des limites universelles. |
| Alarme température | Verrou activé pour une mesure valide strictement supérieure à 8,0 °C; levé seulement pour une mesure valide strictement inférieure à 7,0 °C. Une mesure invalide ne modifie pas ce verrou. |
| Alarme porte | Activée quand la porte reste ouverte pendant plus de 30 000 ms; levée à la fermeture. À exactement 30 000 ms, le délai strict `>` ne l’active pas encore. |
| Défaut capteur | Signalé après la première tentative de lecture des deux capteurs de température, si une mesure de stockage ou d’ambiance est invalide. |
| Avertissement LDR | Condition présente si porte fermée et `lightLevel < 2000`; l’avertissement commence après plus de 5 000 ms continus et s’efface quand la condition disparaît. Le seuil doit être vérifié dans Wokwi. |
| Rafraîchissement LCD | 500 ms minimum entre mises à jour. En avertissement LDR, la ligne normale et `WARN:LIGHT D:CLS` alternent par phases de 2 000 ms. |
| Lecture DHT22 | Intervalle de 2 000 ms. |
| Conversion DS18B20 | Requête non bloquante; lecture après 750 ms. La cadence de requête est suivie séparément de celle du DHT22, avec intervalle configuré à 1 000 ms. |
| Porte et sorties | Stabilisation logicielle de la porte sur 50 ms; clignotement jaune en DOOR_OPEN par phases de 500 ms. |
| Buzzer / journal | Fréquence sonore 2 000 Hz; phases du motif de 400 ms. Journal des relevés périodiques toutes les 2 000 ms; débit série 115200 bauds. |

Si plusieurs causes d’alarme sont actives, la cause présentée suit la priorité température critique, puis délai porte, puis défaut capteur. L’état du système est ALARM dès qu’une cause est présente. Hors alarme, la porte ouverte prime sur COOLING; sinon l’état dépend de l’hystérésis du compresseur. L’avertissement LDR ne remplace pas et ne masque pas une cause d’alarme.

```mermaid
stateDiagram-v2
    [*] --> Initialisation
    Initialisation --> NORMAL: premières tentatives terminées / aucune alarme
    Initialisation --> ALARM: cause d'alarme active
    NORMAL --> COOLING: mesure valide > 6 °C et <= 8 °C
    NORMAL --> DOOR_OPEN: porte ouverte
    COOLING --> NORMAL: mesure valide <= 4 °C / aucune cause
    COOLING --> DOOR_OPEN: porte ouverte sans cause d'alarme
    DOOR_OPEN --> NORMAL: porte fermée / compresseur arrêté
    DOOR_OPEN --> COOLING: porte fermée / compresseur actif
    NORMAL --> ALARM: température critique ou défaut capteur
    COOLING --> ALARM: température critique ou défaut capteur
    DOOR_OPEN --> ALARM: porte > 30 s ou autre cause
    ALARM --> NORMAL: causes levées / porte fermée / compresseur arrêté
    ALARM --> COOLING: causes levées / porte fermée / compresseur actif
    ALARM --> DOOR_OPEN: causes levées / porte encore ouverte
```

`Initialisation` dans le diagramme représente le drapeau `SystemStatus.initializing`, pas une valeur de l’énumération `SystemState`. Si les mesures restent invalides après leurs premières tentatives, le contrôleur peut passer à ALARM pour `SENSOR_FAULT`. L’ouverture de porte est déjà suivie pendant la phase d’initialisation.

## 6. Scénarios de validation dans Wokwi

### Vérifications automatisées

Le 12 décembre 2026, `pio run` a compilé le firmware `esp32dev` avec succès (RAM 22 320 / 327 680 octets; flash 307 929 / 1 310 720 octets). `pio test -c test/platformio_native.ini -e native` a réussi avec 15 tests sur 15. Les tests couvrent la logique du contrôleur, dont les seuils, l’hystérésis, le dépassement du délai de porte, le débordement de `millis()` et les défauts capteurs. Ils ne remplacent pas les essais du montage Wokwi.

### Scénarios Wokwi

Les six scénarios ci-dessous sont documentés comme procédures et résultats attendus. Ils n’ont pas été exécutés dans cette vérification; aucun résultat observé ni aucune capture n’est revendiqué.

| Scénario | Manipulation | Résultat attendu selon le code | Observé | Capture |
|---|---|---|---|---|
| 1. Fonctionnement normal | Régler le DS18B20 à environ 4 °C, fermer la porte, attendre la fin de l’initialisation. | `NORMAL`; compresseur arrêté; LED verte selon l’état; LCD et journal série affichent les relevés valides. | Non exécuté | Capture non disponible |
| 2. Température élevée | Porte fermée; dépasser 8 °C, par exemple régler le DS18B20 à 8,5 °C. | `ALARM` avec cause température; LED rouge active; motif du buzzer; verrou conservé jusqu’à une mesure valide < 7 °C. | Non exécuté | Capture non disponible |
| 3. Refroidissement et hystérésis | À partir d’une température basse, dépasser 6 °C; redescendre dans la bande 4–6 °C, puis atteindre 4 °C ou moins. | Le compresseur démarre au-dessus de 6 °C, conserve son état dans la bande et s’arrête à 4 °C ou moins. `COOLING` est affiché quand le compresseur est en marche et qu’aucune autre priorité d’état ne s’applique. | Non exécuté | Capture non disponible |
| 4. Porte ouverte | À température non critique, déplacer l’interrupteur vers la position qui donne LOW sur GPIO27; garder ouvert plus de 30 s. | `DOOR_OPEN` avant expiration; LED jaune clignotante. Après strictement plus de 30 000 ms, état `ALARM`, cause porte, LED rouge et motif buzzer. Le sens droite/gauche et l’action réelle du relais sont à confirmer en simulation. | Non exécuté | Capture non disponible |
| 5. Retour à la normale | Fermer la porte après alarme porte; pour une alarme température, revenir avec une mesure valide sous 7 °C; régler ensuite à 4 °C ou moins pour obtenir l’arrêt compresseur. | La cause porte s’efface à la fermeture. La cause température persiste à 7 °C et s’efface uniquement sous 7 °C avec une mesure valide. Lorsque toutes les causes sont levées, l’état est déterminé par porte et compresseur. | Non exécuté | Capture non disponible |
| 6. Réactivité et avertissement LDR | En simulation active, modifier température, interrupteur et réglage de lumière LDR; maintenir la condition LDR porte fermée plus de 5 s. | La porte est stabilisée après 50 ms; LCD mis à jour par intervalle de 500 ms; journal périodique 2 s; avertissement LDR visible en alternance et journalisé. Une alarme doit rester prioritaire sur le message d’avertissement. | Non exécuté | Capture non disponible |

Pour chaque scénario, consigner les réglages appliqués, l’état affiché, les voyants et le relais, le son entendu le cas échéant, ainsi que les messages du moniteur série. Capturer le résultat réel après exécution; ne pas remplacer une capture manquante par une capture illustrative.

## 7. Limites connues et améliorations

Le projet décrit est une simulation. Il ne doit pas piloter directement une chambre froide réelle : les capteurs, le relais, les protections électriques, la calibration, la redondance et les règles d’exploitation réelles ne sont pas qualifiés par ce mini-projet. Le relais et sa LED bleue représentent une charge simulée, pas un compresseur physique. Le sens actif du contact COM/NO et la correspondance entre GPIO26 haut, relais et LED bleue nécessitent une vérification visuelle dans Wokwi.

Le circuit alimente l’écran LCD par 5 V tout en reliant ses lignes I2C à l’ESP32. Un écran ou adaptateur I2C réel peut tirer SDA/SCL vers 5 V; les entrées de l’ESP32 sont en logique 3,3 V. Une réalisation matérielle devrait vérifier les niveaux électriques et employer une adaptation de niveau appropriée selon le module LCD. Le GPIO15 est une broche de démarrage/strapping sur l’ESP32; le câblage et l’état du DHT22 au reset peuvent influencer le démarrage d’une carte réelle. Le GPIO34 est une entrée analogique uniquement, ce qui correspond à son emploi comme entrée LDR.

Le seuil LDR `2000` et le sens de lecture sont des paramètres de simulation à valider avec le curseur et l’attribut `lux` de Wokwi. La position droite/gauche du commutateur doit aussi être confirmée sur le circuit. Le DS18B20 est la référence de température du stockage dans le code; la température DHT22 n’est pas affichée numériquement sur le LCD, qui affiche la température de stockage et l’humidité. Au démarrage, la porte est lue immédiatement; la stabilisation logicielle s’applique aux changements observés en fonctionnement.

Améliorations possibles, après validation du scénario : calibrer les seuils selon les exigences métier réelles, documenter la valeur ADC observée pour chaque état LDR, ajouter une procédure de calibration, enregistrer des historiques persistants, surveiller les défaillances de communication I2C et tester les limites électriques du montage dans une conception dédiée. Ces pistes ne sont pas implémentées par le code décrit ici.

## 8. Liens et livrables externes

- Projet Wokwi en ligne : aucun lien public n’est configuré dans les fichiers du projet local. Il reste à créer ou publier et vérifier pour la remise.
- Dépôt GitHub (facultatif) : [À COMPLÉTER — coller le lien du dépôt, si applicable].
- Captures Wokwi : aucune capture réelle n’a été produite pendant cette vérification. Ajouter une capture du circuit et celles des six scénarios après exécution.
