# Sonde température — STM32 + I2C (TMP102) + UART

Projet personnel : lecture d'un capteur de température TMP102 en I2C
sur un microcontrôleur STM32 (HAL), envoi des mesures sur UART, gestion
d'un bouton utilisateur avec debounce logiciel et d'un timer périodique.

## Contexte et méthode

Ce projet a été **développé et validé en simulation** avec
[Renode](https://renode.io/) (STM32F4 Discovery virtuelle + modèle de
capteur TMP102 custom), plutôt que sur matériel physique, pour itérer
rapidement. Le portage sur une vraie carte STM32F4 Discovery + capteur
TMP102 réel est prévu ensuite (le code HAL est écrit pour tourner tel
quel sur la cible réelle, aucune dépendance à la simulation).

Ce choix méthodologique est assumé et documenté : c'est une pratique
courante en développement embarqué professionnel (émulation avant
disponibilité du matériel, tests en CI sans banc de test physique).

## Structure du dépôt

```
firmware/Core/Inc/tmp102.h      driver TMP102 : conversion + prototypes
firmware/Core/Inc/debounce.h    debounce logiciel du bouton
firmware/Core/Src/tmp102.c      logique de conversion/formatage (portable)
firmware/Core/Src/debounce.c    logique de debounce (portable)
firmware/Core/Src/main.c        firmware complet (HAL STM32 : I2C, TIM, UART, EXTI)
tests/                          tests unitaires Catch2 + CMake (host, sans carte)
sim/TMP102.cs                   modèle C# du capteur TMP102 pour Renode
sim/tmp102_sensor.repl          instancie le capteur sur le bus I2C1
sim/stm32_tmp102.resc           script de simulation Renode
docs/test_summary.txt           sortie réelle des tests (15 assertions, 100% OK)
```

## Tests unitaires (déjà exécutés, voir docs/test_summary.txt)

La logique de conversion (registre TMP102 → °C), le formatage des
trames UART et le debounce sont **séparés du HAL** et testés sur PC,
sans carte ni simulateur :

```bash
cd tests
mkdir build && cd build
cmake ..
cmake --build .
./unit_tests --success
```

Résultat obtenu : **15 assertions, 7 tests, 100% de réussite**.

## Reproduire la simulation Renode (captures d'écran)

1. Installer Renode : https://renode.io/#downloads (Windows .msi ou
   paquet Linux — fonctionne aussi dans une VM Sparky Linux).
2. Compiler le firmware pour cible ARM avec la toolchain
   `arm-none-eabi-gcc` + STM32CubeF4 HAL (projet STM32CubeIDE à générer
   à partir de `firmware/Core`, cible STM32F407VG). Le binaire produit
   doit être placé en `firmware/build/sonde_temperature.elf`.
3. Lancer la simulation :
   ```
   cd sim
   renode stm32_tmp102.resc
   ```
4. Deux fenêtres s'ouvrent : le moniteur Renode et l'analyseur UART2,
   qui affiche les trames `T=23.00C` reçues en direct.
5. Pour la capture "façon analyseur logique" des transactions I2C,
   la commande `sysbus LogPeripheralAccess i2c1 true` du script logge
   chaque accès registre (adresse, lecture/écriture, données) dans la
   fenêtre du moniteur — à copier/coller en capture d'écran.

> Note : `sim/TMP102.cs` est un modèle minimal écrit pour ce projet, en
> C# (Renode n'a pas de modèle TMP102 intégré nativement, mais compile le
> C# à la volée — pas besoin d'installer quoi que ce soit). Il implémente
> la vraie interface `II2CPeripheral` de Renode, avec exactement le même
> format de registre que le vrai TMP102 (12 bits, complément à 2,
> 0.0625°C/LSB) — celui que décode `firmware/Core/Src/tmp102.c`. La
> température se règle en direct depuis le moniteur Renode :
> `sensorTmp102 Temperature 28.5`.

## Pourquoi cette architecture

La séparation entre logique pure (`tmp102.c`, `debounce.c`) et couche
matérielle (`main.c`, fonctions HAL) permet de tester l'essentiel du
comportement sans dépendre du matériel ou du simulateur — une pratique
directement transférable aux tests que j'ai mis en place sur mes
autres projets (couverture Jest, CI/CD).
