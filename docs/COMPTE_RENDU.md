# Rapport technique — Driver TMP102 sur STM32F407 (Simulation Renode)

---

## 1. Rappel des concepts "Bare-Metal" vs C++ Desktop

En C++ classique sur PC, votre code s'exécute au-dessus d'un système d'exploitation (Linux, Windows) :
* L'OS charge le programme en RAM, gère la mémoire virtuelle, et appelle `main()`.
* Pour attendre 1 seconde, vous utilisez `std::this_thread::sleep_for()`, et l'OS libère le CPU pour d'autres tâches.

En **bare-metal** (sur microcontrôleur, sans OS) :
* **Aucun OS** : Votre code est la seule chose qui s'exécute au démarrage du composant.
* **Mémoire physique directe** : Pas de mémoire virtuelle. L'adresse `0x08000000` est physiquement de la mémoire Flash (votre code), l'adresse `0x20000000` est de la RAM.
* **Les registres (MMIO)** : Pour discuter avec du matériel (UART, I2C), le CPU lit ou écrit à des adresses mémoire spécifiques. Écrire à l'adresse `0x40005404`, c'est envoyer un octet sur la prise série.
* **Le Linker Script (`.ld`)** : En C++ PC, le pointeur de fonction est géré de façon transparente. Ici, un fichier texte explique explicitement au compilateur (`arm-none-eabi-gcc`) où ranger chaque fonction en Flash et chaque variable en RAM.

---

## 2. Architecture du projet et chaîne de compilation

L'objectif du projet est de lire la température d'un capteur I2C (TMP102) relié à un microcontrôleur STM32F407, puis d'envoyer le résultat sur un port série (UART).

```text
 ┌─────────────────────────────────────────────────────────────┐
 │                  Microcontrôleur STM32F407                  │
 │                                                             │
 │  ┌──────────────┐   I2C    ┌─────────────────────────────┐  │
 │  │ Cœur Cortex  │ ◄──────► │ Capteur TMP102 (Simulé C#)  │  │
 │  │      -M4     │          └─────────────────────────────┘  │
 │  │              │   UART   ┌─────────────────────────────┐  │
 │  │              │ ───────► │ Moniteur Série (Console PC) │  │
 │  └──────────────┘          └─────────────────────────────┘  │
 └─────────────────────────────────────────────────────────────┘
```

### Choix de conception
1. **Séparation Métier / Matériel** : La logique de conversion des octets bruts en degrès Celsius (`float`) est isolée dans un module pur C/C++. Cela permet d'exécuter **15 tests unitaires sous Catch2 directement sur PC**, sans compiler pour ARM ni lancer de simulateur.
2. **Simulation sous Renode** : Plutôt que d'acheter une carte physique, la carte et le capteur sont simulés par **Renode** (un émulateur matériel open source). Le capteur TMP102 y est codé en C# (`II2CPeripheral`) pour simuler les réponses du vrai composant électronique.

---

## 3. Le problème : Une seule mesure, puis le système freeze totalement

### Symptôme
Au lancement sous Renode, l'UART affiche parfaitement la première température : `T=23.00C`. Mais ensuite, le programme se fige indéfiniment. Rien d'autre ne s'affiche, que l'on utilise une boucle d'attente, un timer matériel, ou la fonction `HAL_Delay(1000)`.

### Comprendre les Interruptions et la Table des Vectorisations

Pour comprendre la cause du bug, il faut comprendre comment un CPU ARM gère les événements matériels.

#### Qu'est-ce qu'une Interruption (IT) ?
En C++ PC, pour être notifié d'un événement, on utilise un *callback* ou un thread. Sur microcontrôleur, une **interruption** est un signal matériel : le CPU stoppe **immédiatement** l'exécution du code en cours, sauvegarde ses registres sur la pile, et saute à une adresse mémoire précise pour exécuter une routine spéciale (ISR — *Interrupt Service Routine*).

#### La Table des Vectorisations = La "vtable" matérielle
Comment le CPU sait-il à quelle adresse mémoire sauter lors d'une interruption ? Grâce à la **Table des Vectorisations**.

C'est littéralement un tableau de pointeurs de fonctions placé tout au début de la mémoire Flash (`0x08000000`). Chaque case du tableau a un rôle fixe gravé dans l'architecture du CPU :

| Index / Offset | Exception ARM | Concept équivalent C++ | Rôle |
|---|---|---|---|
| Index 0 (`0x00`) | Stack Pointer | Pointeur de pile initial | Adresse initiale du haut de la RAM |
| Index 1 (`0x04`) | Reset | `main()` (Point d'entrée) | Adresse du code exécuté au démarrage |
| Index 2..14 | HardFault, etc. | Exceptions `std::exception` | Gestion des crashs matériels (accès mémoire interdit, etc.) |
| **Index 15 (`0x3C`)** | **SysTick** | **Timer cadencé par l'horloge** | **Interruption déclenchée toutes les 1 ms** |
| Index 16+ | NVIC (USART, I2C...) | Callbacks d'E/S | Interruptions des périphériques externes |

---

## 4. L'Enquête bas niveau : Démontage de deux pièges

### Piège n°1 : L'illusion d'optique du désassembleur (`.thumb_set`)

En inspectant le pointeur d'instruction (PC) du CPU bloqué via l'outil de débogage `objdump`, le CPU semblait être coincé dans la fonction `ADC_IRQHandler` (l'interruption du convertisseur Analogique->Numérique). Or, nous n'avions jamais activé l'ADC !

**Explication du piège** :
Dans le fichier d'assemblage de démarrage (`startup_stm32f407xx.s`), les interruptions non utilisées sont déclarées ainsi :

```assembly
.weak SysTick_Handler
.thumb_set SysTick_Handler, Default_Handler

.weak ADC_IRQHandler
.thumb_set ADC_IRQHandler, Default_Handler

Default_Handler:
    b .  /* "b ." est une boucle infinie en assembleur ARM (Jump to self) */
```

* `.weak` : Signifie que la fonction peut être remplacée ("surchargée") si vous la réécrivez dans votre code C/C++.
* `.thumb_set` : Si vous ne la réécrivez pas, le compilateur redirige le pointeur vers `Default_Handler` (une boucle infinie).

Comme **toutes** les interruptions non implémentées pointent vers la **même adresse mémoire** (celle de `Default_Handler`), le désassembleur `objdump` prend arbitrairement le premier nom qu'il trouve dans sa table des symboles. Il affichait `ADC_IRQHandler`, mais en réalité, le CPU était coincé dans `Default_Handler` !

---

### Piège n°2 : Identifier la vraie interruption grâce au registre `IPSR`

Pour savoir quelle interruption avait *vraiment* envoyé le CPU dans `Default_Handler`, il fallait interroger le processeur directement.

Le cœur ARM Cortex-M4 possède un registre d'état interne appelé **xPSR**, dont les 6 premiers bits forment le registre **IPSR** (*Interrupt Program Status Register*). L'IPSR contient le numéro exact de l'exception actuellement traitée par le CPU.

```text
   Registre xPSR du Cortex-M4
  ┌──┬──┬──┬──┬───┬───────────────────┬──────────────┐
  │N │Z │C │V │Q │   ... Inactif ... │ IPSR (0 à 5) │
  └──┴──┴──┴──┴───┴───────────────────┴──────────────┘
                                            │
                                            └─ ID de l'interruption en cours
```

Pour lire ce registre au moment du crash sans dépendre d'aucune bibliothèque C, le fichier d'assemblage `startup_stm32f407xx.s` a été modifié temporairement pour piéger la valeur dans la RAM :

```assembly
Default_Handler:
    mrs r0, ipsr          /* 1. Copie le registre matériel IPSR dans le registre R0 */
    ldr r1, =0x20000000   /* 2. R1 prend l'adresse mémoire du début de la RAM */
    str r0, [r1]          /* 3. Écrit la valeur de R0 à l'adresse 0x20000000 */
    b .                   /* 4. Maintient la boucle infinie */
```

Une fois le système bloqué sous Renode, la lecture de la RAM à l'adresse `0x20000000` a révélé le nombre : **`15`** (`0x0F`).

Un coup d'œil à la table des vectorisations (section 3) confirme l'identité du coupable : **L'exception 15 est l'interruption SysTick**.

---

## 5. Cause Racine et Résolution

### Pourquoi l'interruption SysTick se levait-elle ?
La bibliothèque d'abstraction matérielle de ST (`HAL_Init()`) configure automatiquement le timer matériel **SysTick** au démarrage pour qu'il génère une interruption toutes les millisecondes (1 kHz). C'est ce timer qui sert de référence de temps pour les fonctions comme `HAL_Delay()`.

1. Au démarrage, le CPU s'exécute, lance `main()`, et effectue la toute première lecture I2C. Tout fonctionne.
2. Au bout de **1 millisecondes**, le timer SysTick expire et lève l'interruption n°15.
3. Le CPU cherche la fonction `SysTick_Handler()` dans la table des vectorisations.
4. Comme nous n'avions pas écrit cette fonction dans notre code C, la directive `.thumb_set` a redirigé le CPU vers `Default_Handler` (la boucle infinie).
5. Le CPU est resté piégé là pour toujours, empêchant toute la suite du programme de s'exécuter.

### La Solution

Il a suffi d'implémenter la fonction `SysTick_Handler()` dans notre code C pour intercepter l'interruption et incrémenter le compteur de temps de la HAL :

```c
// Cette fonction est automatiquement appelée par le CPU toutes les 1 ms
void SysTick_Handler(void)
{
    HAL_IncTick(); // Incrémente le compteur interne de millisecondes
}
```

---

## 6. Conclusion et Bilan

Grâce à l'implémentation de `SysTick_Handler()` :
* Le compteur de millisecondes de la HAL est maintenant correctement incrémenté.
* La fonction `HAL_Delay(1000)` fonctionne de manière nominale.
* Le système lit la température du capteur TMP102 en boucle continue sous Renode sans aucun blocage.

L'utilisation d'une méthodologie d'investigation bas niveau (instrumentation assembleur direct, inspection des registres du cœur ARM Cortex-M) a permis de résoudre un bug bloquant en remontant directement à la cause racine matérielle.