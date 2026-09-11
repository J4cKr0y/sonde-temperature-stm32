## Import direct dans STM32CubeIDE

1. **File → Import → General → Existing Projects into Workspace**
2. Browse vers ce dossier `firmware/` — normalement l'IDE devrait
   détecter automatiquement les sources dans `Core/Src`, `Drivers/`
   et le linker script.
3. Si l'IDE ne propose pas de projet CMake/Makefile automatiquement
   à l'import, le plus simple reste de créer un nouveau projet vide
   ("STM32 CMake Project" comme précédemment) puis d'y copier-coller
   ces fichiers par-dessus, en gardant la même arborescence
   (`Core/Inc`, `Core/Src`, `Drivers/...`, `Startup/`, le `.ld`).


# Compiler en ligne de commande (méthode de secours)

L'import dans STM32CubeIDE continue de poser souci, voici comment
compiler ce firmware directement en ligne de commande.

## Windows (cmd.exe)

Un script prêt à l'emploi est fourni : **`firmware/build.bat`**.

1. Ouvre une invite de commande (`cmd.exe`), pas PowerShell ni Git Bash.
2. `cd` dans le dossier `firmware` du projet (celui qui contient
   `Core`, `Drivers`, `Startup`, `build.bat`).
3. Lance simplement :
   ```
   build.bat
   ```
4. Le script cherche automatiquement `arm-none-eabi-gcc` (d'abord dans
   ton PATH, sinon dans l'installation STM32CubeIDE sous `C:\ST\...`).
   S'il ne le trouve pas, il te le dit clairement.
5. En cas de succès, le fichier `firmware\build\sonde_temperature.elf`
   est créé — c'est celui à utiliser dans Renode.

## Git Bash / WSL / Linux 

Version Bash (ne fonctionne PAS dans `cmd.exe` classique) :

```bash
cd firmware

INCLUDES="-ICore/Inc -IDrivers/STM32F4xx_HAL_Driver/Inc -IDrivers/CMSIS/Include -IDrivers/CMSIS/Device/ST/STM32F4xx/Include"
DEFS="-DSTM32F407xx -DUSE_HAL_DRIVER"
CFLAGS="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -std=gnu11 -O0 -g -Wall $DEFS $INCLUDES"

mkdir -p obj

for f in Core/Src/*.c Drivers/STM32F4xx_HAL_Driver/Src/*.c Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c; do
  base=$(basename "$f" .c)
  arm-none-eabi-gcc $CFLAGS -c "$f" -o "obj/$base.o"
done

arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
  -c Startup/startup_stm32f407xx.s -o obj/startup.o

arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
  --specs=nano.specs -u _printf_float -Wl,--gc-sections -TSTM32F407VGTX_FLASH.ld \
  obj/*.o -o build/sonde_temperature.elf
```

Le fichier `build/sonde_temperature.elf` obtenu est celui à charger
dans Renode (`$bin?=@../firmware/build/sonde_temperature.elf` dans
`sim/stm32_tmp102.resc`).

> **Piège classique newlib-nano** : `--specs=nano.specs` désactive par
> défaut le support des flottants (`%f`) dans `printf`/`snprintf`, pour
> réduire la taille du binaire. Sans le flag `-u _printf_float` à
> l'édition de liens, `tmp102_format_uart_frame()` (qui utilise `%.2f`)
> produirait une chaîne vide à la place du nombre — visible en
> simulation par un message du style `T=C` au lieu de `T=23.00C`.
> `firmware/build.bat` inclut déjà ce flag.

