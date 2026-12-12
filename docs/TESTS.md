# Vérification du projet S.C.C.S.

Date de vérification : 12 décembre 2026. Répertoire du projet : `C:\SCCS`.

## Résumé des commandes réellement exécutées

| Test | Commande ou manipulation | Attendu | Résultat réel | Statut |
|---|---|---|---|---|
| Build ESP32 normal | `pio run` | Firmware `esp32dev` compilé | Succès après correction LCD; RAM 22 320 / 327 680 octets (6,8 %), flash 307 929 / 1 310 720 octets (23,5 %). Deux avertissements OneWire sont visibles dans cette compilation. | RÉUSSI le 12/12/2026 |
| Build avec `-Wall -Wextra` | `pio run -c test/platformio_warnings.ini -e esp32dev` | Build terminé, avertissements attribués | Première exécution interrompue par la disparition de fichiers `.d` de build; relance séquentielle réussie. Deux warnings provenant de `.pio/libdeps/esp32dev/OneWire/OneWire.cpp` lignes 599–600 : tokens supplémentaires après `#undef`. Aucun warning du code du projet dans cette commande. | RÉUSSI (à la relance) |
| Analyse statique | `pio check -c test/platformio_warnings.ini -e esp32dev` | Analyse sans problème de sévérité haute/moyenne | PASSED, 0 HIGH, 0 MEDIUM, 21 LOW : 18 dans `src` et 3 dans des bibliothèques. Détail ci-dessous. | RÉUSSI |
| Tests natifs | `pio test -c test/platformio_native.ini -e native` | Tous les cas du contrôleur réussissent | 15 tests réussis, 0 échoué; la durée varie selon l’exécution et la machine. | RÉUSSI le 12/12/2026 |
| Simulation interactive | Vérifier six scénarios dans Wokwi | Résultats écran/LED/relais/buzzer/série observés | `wokwi-cli`/`wokwi` non trouvés par `Get-Command`; `WOKWI_CLI_TOKEN` absent. Les scénarios ci-dessous sont des instructions manuelles, ils n’ont pas été exécutés. | NON EXÉCUTÉ |

### Avertissements et constats de l’analyse statique

**Bibliothèques :**

- Build `-Wall -Wextra` : OneWire, lignes 599 et 600, `extra tokens at end of #undef directive`.
- `pio check` : `LiquidCrystal_I2C.h:85`, méthode `write` non marquée `override`; `OneWire.h:73` et `DallasTemperature.h:74`, constructeurs à un argument non `explicit`.

**Projet (`src`, 18 LOW, analyse antérieure) :**

- `unusedFunction` : `alarm_begin`, `alarm_update`; `controller_begin`, `controller_update`, `controller_status`, `state_name`, `alarm_cause_name`; `display_begin`, `display_update`; `logger_begin`, `logger_log_status`, `logger_log_state`, `logger_log_light_warning`; `setup`, `loop`; `sensors_begin`, `sensors_update`, `sensors_data`.
- Ces fonctions sont des points d’entrée/API appelés depuis les autres unités ou par le framework Arduino. Le diagnostic provient de l’analyse statique individuelle; le build et les tests réussissent.

## Cas natifs couverts

Les tests sont dans `test/native/tests/test_controller/test_main.cpp`; ils testent le contrôleur avec des échantillons simulés et une horloge `uint32_t` simulée. Résultat de la dernière exécution : **15/15 réussis**.

| Cas demandé | Test | Résultat réel | Statut |
|---|---|---|---|
| Bande normale | `test_normal_temperature_band_is_idle` | NORMAL, aucune alarme, compresseur arrêté à 5 °C | RÉUSSI |
| Compresseur démarre au-dessus de 6 °C; seuil exact 6 °C | `test_temperature_above_cooling_on_starts_compressor`, `test_door_open_temperature_and_threshold_equalities` | Démarre à 6,1 °C; reste arrêté à 6,0 °C | RÉUSSI |
| Compresseur s’arrête à 4 °C ou moins; hystérésis entre les seuils | `test_temperature_at_cooling_off_stops_compressor`, `test_hysteresis_preserves_previous_compressor_state` | Arrêt à 4,0 °C; l’état précédent est conservé à 5 °C | RÉUSSI |
| Alarme température au-dessus de 8 °C, seuil exact 8 °C | `test_critical_temperature_hysteresis_edges` | Pas d’alarme à 8,0 °C; alarme à 8,1 °C | RÉUSSI |
| Levée seulement sous 7 °C, seuil exact 7 °C | `test_critical_temperature_hysteresis_edges` | Alarme maintenue à 7,5 °C et 7,0 °C; effacée à 6,9 °C | RÉUSSI |
| Séquence 8,5 °C → sonde invalide → 7,5 °C | `test_critical_latch_survives_temporary_sensor_fault` | La cause température reste active après l’erreur et à 7,5 °C | RÉUSSI |
| Porte : exactement 30 000 ms et au-delà | `test_door_timeout_strict_boundary_and_close_reset` | Pas d’alarme à 30 000 ms; alarme à 30 001 ms | RÉUSSI |
| Fermeture remet à zéro la durée et l’alarme porte | `test_door_timeout_strict_boundary_and_close_reset` | Fermeture : cause NONE; nouvelle ouverture repart sans alarme immédiate | RÉUSSI |
| Débordement de `millis()` | `test_door_timeout_survives_millis_rollover` | Temporisation correcte en franchissant `UINT32_MAX` | RÉUSSI |
| DS18B20 déconnecté (-127 °C), NaN DHT/température | `test_disconnected_and_nan_sensors_raise_sensor_fault` | Cause SENSOR_FAULT | RÉUSSI |
| Valeur stockage hors plage (70 °C) et retour valide | `test_out_of_range_storage_sample_faults_then_recovers_to_normal` | L’échantillon fourni comme invalide déclenche SENSOR_FAULT; un échantillon valide à 5 °C ramène NORMAL | RÉUSSI |
| Démarrage avant premier échantillon | `test_startup_waits_for_first_sensor_attempts_without_false_fault` | INIT, sorties logiques inactives; traitement normal après la disponibilité des deux échantillons | RÉUSSI |
| Retour à NORMAL après disparition des causes | `test_out_of_range_storage_sample_faults_then_recovers_to_normal`, `test_door_timeout_strict_boundary_and_close_reset` | Causes effacées, température à 5 °C : NORMAL | RÉUSSI |

Limite : la suite native compile seulement `controller.cpp` (voir `test/platformio_native.ini`). Le test de 70 °C fournit au contrôleur le résultat `storageTempValid=false`; il ne teste pas matériellement la validation de plage dans `sensors.cpp`. Celle-ci est contrôlée ici par lecture du code : bornes inclusives `STORAGE_TEMP_MIN_C` et `STORAGE_TEMP_MAX_C` dans `include/config.h`.

## Règles statiques vérifiées

| Test | Commande ou manipulation | Attendu | Résultat réel | Statut |
|---|---|---|---|---|
| Absence de délais bloquants | `rg -n -i '\bdelay\s*\(|\bdelayMicroseconds\s*\(' src include` | Aucun résultat | Aucun appel correspondant dans `src/` ou `include/`. | RÉUSSI |
| Temporisations non bloquantes | `rg -n 'uint32_t|now\s*-|millis\(\)\s*-|fakeMillis\s*-' src include test` | Délais comparés par soustraction non signée | Les marqueurs temporels et paramètres de durée sont `uint32_t`; comparaisons observées sous la forme `now - marqueur` dans sensors, controller, display, alarm et main. Les tests vérifient le débordement de la porte. | RÉUSSI |
| Broches et seuils centralisés | Recherche des usages numériques et `config::` dans `src/` et `include/` | Valeurs de broches/seuils définies dans `include/config.h` | Les broches et seuils de scénario sont déclarés dans `include/config.h`; les modules les utilisent via `config::`. Les nombres de formatage, tailles/types et niveaux logiques ne sont pas des seuils matériels. | RÉUSSI |
| Broches câblées | Script Python lisant `config.h` et les connexions JSON | Chaque broche de configuration présente dans une connexion | 11/11 broches connectées : DS18B20 4, DHT22 15, porte 27, LDR 34, SDA 21, SCL 22, relais 26, buzzer 25, LED verte 13, jaune 14, rouge 33. | RÉUSSI |
| Structure JSON et extrémités de connexions | `json.loads(diagram.json)` et vérification des identifiants de pièces | JSON valide et pièces de connexion déclarées | JSON valide; aucune extrémité de connexion ne vise un identifiant absent de `parts` (le moniteur série est une extrémité spéciale Wokwi). | RÉUSSI |
| Polarité buzzer | Vérification des connexions dans `diagram.json` | pin 2 signal GPIO25, pin 1 GND | `buzzer:2` ↔ `esp:25`; `buzzer:1` ↔ `esp:GND.1`. | RÉUSSI |

Les durées d’exécution sont comparées avec la soustraction non signée `now - start` (par exemple `src/controller.cpp`, `controller_update`; `src/sensors.cpp`, `sensors_update`). Cette écriture reste correcte lors du débordement d’un compteur `uint32_t`, tant que la durée suivie est inférieure à sa période complète.

## Fiches de vérification manuelle Wokwi

Les commandes d’interface et les états ci-dessous sont des attentes déduites de `diagram.json`, `include/config.h`, `src/controller.cpp`, `src/display.cpp`, `src/alarm.cpp` et `src/logger.cpp`. **Ils ne constituent pas des résultats Wokwi observés.** Faire les six essais pendant une même session si souhaité; laisser le moniteur série ouvert à 115200 bauds.

| Scénario | Réglages et attente | Vérifications à relever |
|---|---|---|
| 1. Fonctionnement normal | DS18B20 à 4 °C; porte fermée (curseur du côté qui donne `D:CLS`); éclairage LDR au-dessus du seuil ADC de 2000. Attendre l’initialisation puis quelques secondes. | LCD : température, humidité lue, `NORMAL D:CLS`; LED verte allumée; jaune/rouge éteintes; relais et LED bleue compresseur arrêtés; buzzer muet. Série : `state=NORMAL alarm=NONE`, puis lignes périodiques. |
| 2. Température élevée | Passer le curseur DS18B20 à 8,5 °C et attendre la prochaine conversion/lecture, environ 1 s plus sa période de conversion. | LCD `ALM:TEMP HIGH`; LED rouge allumée; buzzer intermittent; relais de compresseur activé au-dessus de 6 °C (la charge bleue dépend du contact NO); série `state=ALARM alarm=TEMP_CRITICAL`. |
| 3. Refroidissement et hystérésis | Partir de 4 °C, augmenter à 6,1 °C; ensuite descendre vers 5 °C, puis à 4 °C. Attendre chaque actualisation du DS18B20. | À 6,1 °C : COOLING, jaune fixe, relais activé. À 5 °C : reste en COOLING. À 4 °C : compresseur coupé et NORMAL/verte. Confirmer événements d’état sur la série. |
| 4. Porte ouverte plus de 30 s | Laisser température à 4–5 °C. Actionner l’interrupteur en position qui affiche `D:OPEN`. Attendre la stabilisation (50 ms), puis dépasser 30 s. | D’abord `DOOR_OPEN`, jaune clignotante (500 ms), pas encore d’alarme à 30 000 ms; après 30 000 ms : LCD `ALM:DOOR 30s`, rouge et buzzer intermittents. Série : transition `DOOR_OPEN`, puis `ALARM` avec `DOOR_TIMEOUT`. |
| 5. Retour à la normale | Depuis une alarme porte, fermer la porte; depuis une alarme température, descendre sous 7 °C puis jusqu’à 4 °C si le compresseur est resté actif. Enlever toute cause capteur. | À la fermeture, la temporisation porte repart à zéro. Après disparition de toutes causes : `NORMAL`, verte allumée, rouge et buzzer éteints, relais arrêté à 4 °C. Série : `alarm=NONE`. |
| 6. Réactivité | Pendant la simulation, changer plusieurs fois température, porte et curseur LDR. Pour avertissement lumière : porte fermée et ADC inférieur à 2000 pendant plus de 5 s. Observer aussi le démarrage. | Pas de gel apparent : affichage actualisé toutes les 500 ms, DHT lu toutes les 2 s, série périodique toutes les 2 s. Au démarrage LCD INIT et sorties inactives jusqu’aux premiers échantillons. L’avertissement LDR alterne sur LCD sans remplacer une alarme; événements `light_warning=true/false` sur série. |

Pour la porte, le sens exact du curseur doit être confirmé dans la simulation par l’indication `D:OPEN`/`D:CLS`; le README indique la poignée vers la droite pour OPEN et vers la gauche pour CLS. Pour le LDR, le README du projet précise que l’ADC plus faible correspond à la lumière détectée dans ce module Wokwi; régler le curseur jusqu’à déclencher puis lever l’avertissement.

## Correction appliquée après cet audit

`src/display.cpp` vérifie maintenant aussi `ambientValid` avant d’afficher l’humidité. Si le DS18B20 est valide mais que le DHT22 ne l’est pas, l’écran affiche la température de stockage et `H:--%`. Le build ESP32 et les 15 tests natifs réussissent après cette correction. La suite native couvre le contrôleur, pas le rendu du LCD; cette branche d’affichage a été vérifiée par lecture du code et doit être confirmée visuellement dans Wokwi.

## Captures d’écran à prendre

1. Scénario normal : circuit, LCD, LED verte, relais/charge bleue et moniteur série.
2. Alarme température : LCD `ALM:TEMP HIGH`, LED rouge et série.
3. Refroidissement : relais fermé/charge bleue à 6,1 °C puis relais ouvert à 4 °C.
4. Porte ouverte avant le délai puis alarme après plus de 30 s : LCD, LED jaune/rouge et série.
5. Retour à la normale après fermeture/abaissement de température : LCD, LED, relais et série.
6. Réactivité et avertissement LDR : entrée LDR, alternance LCD, journaux série; capture du message INIT au démarrage si possible.
7. (Utile pour le rapport) Une capture de la polarité du buzzer dans le circuit montrant `pin 2` reliée au GPIO25 et `pin 1` à GND.
