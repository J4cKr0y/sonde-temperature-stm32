# Mini serre connectée — STM32 + I2C (TMP102, SHT31, BH1750) + UART

Projet personnel parti d'une simple sonde de température (STM32 + TMP102
+ UART) et étendu en **station de mesure pour mini serre** : trois capteurs
I2C sur le même bus (température, humidité, luminosité), un timer périodique
en interruption, un bouton utilisateur avec debounce logiciel, et un envoi
des mesures sur UART vers un PC.

## Capteurs

| Grandeur | Capteur | Adresse I2C | Format UART |
|---|---|---|---|
| Température | TMP102 | `0x48` | `T=23.00C` |
| Humidité | SHT31 | `0x44` | `H=65.00%` |
| Luminosité | BH1750 | `0x23` | `L=2500lx` |

Les trois capteurs partagent le même bus I2C1 (SDA/SCL) — chacun a sa propre
adresse 7 bits, aucun conflit.

## Contexte et méthode

Ce projet a été **développé et validé en simulation** avec
[Renode](https://renode.io/) (STM32F4 Discovery virtuelle + modèles de
capteurs custom écrits en C#), plutôt que sur matériel physique, pour itérer
rapidement. Le code HAL est écrit pour tourner tel quel sur la cible
réelle, aucune dépendance à la simulation.

Le débogage a été long et instructif — voir `docs/COMPTE_RENDU.md` pour
le détail complet (diagnostic bas niveau, registres matériels, cause
racine identifiée avec certitude : un gestionnaire d'interruption
SysTick manquant).

## Structure du dépôt

```
firmware/Core/Inc/tmp102.h, sht31.h, bh1750.h   drivers capteurs : conversion + prototypes
firmware/Core/Inc/debounce.h                    debounce logiciel du bouton
firmware/Core/Src/tmp102.c, sht31.c, bh1750.c   logique de conversion/formatage (portable)
firmware/Core/Src/debounce.c                    logique de debounce (portable)
firmware/Core/Src/main.c                        firmware complet (HAL STM32 : I2C, TIM2, UART, EXTI)
firmware/Startup/                               fichier de démarrage (startup .s) + patch diagnostic
firmware/Drivers/                               HAL STM32F4 + CMSIS (dépôts officiels ST/ARM)
firmware/build.bat, build.sh                    scripts de compilation (Windows / Linux)
tests/                                          tests unitaires Catch2 + CMake (host, sans carte)
sim/TMP102.cs, SHT31.cs, BH1750.cs              modèles C# des capteurs pour Renode
sim/tmp102_sensor.repl                          instancie les trois capteurs sur le bus I2C1
sim/stm32_tmp102.resc                           script de simulation Renode (session continue)
sim/run_once.resc, run_demo.sh                  solution de secours (relances multiples)
docs/BUILD.md                                   guide de compilation détaillé
docs/COMPTE_RENDU.md                            historique complet du debug
docs/test_summary.txt                           sortie réelle des tests (33 assertions, 100% OK)
```

## Tests unitaires

La logique de conversion (valeurs brutes des registres → unités physiques) et
le formatage des trames UART sont **séparés du HAL** et testés sur PC, sans
carte ni simulateur :

```bash
cd tests
mkdir build && cd build
cmake ..
cmake --build .
./unit_tests --success
```

Résultat obtenu : **33 assertions, 18 tests, 100% de réussite**.

## Compiler et lancer la simulation

Voir `docs/BUILD.md` pour le détail complet. En résumé :

```bash
# Windows
cd firmware && build.bat

# Linux / Git Bash
./build.sh

# Simulation
cd sim && renode stm32_tmp102.resc
```

La session Renode simule automatiquement **une journée dans la serre**
(matin frais et humide, midi chaud et lumineux, soir qui se calme) en
~32 secondes, en faisant varier les trois capteurs à chaque palier — sans
intervention manuelle.

## Pistes d'évolution

- Actionneurs (ventilateur, pompe d'arrosage) pilotés par seuils sur
  l'humidité/température.
- Alerte (LED/buzzer) hors plage.
- Bouton : bascule mode automatique / manuel.
- Liaison réseau (module Wi-Fi en UART) pour le côté "connecté".
