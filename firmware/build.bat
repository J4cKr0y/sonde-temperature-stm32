@echo off
setlocal enabledelayedexpansion

REM --- Ce script doit etre lance depuis le dossier "firmware" du projet ---
REM --- (celui qui contient Core, Drivers, Startup, STM32F407VGTX_FLASH.ld) ---

REM 1) Localiser arm-none-eabi-gcc
where arm-none-eabi-gcc >nul 2>nul
if %errorlevel%==0 (
    set "GCC=arm-none-eabi-gcc"
    set "SIZE=arm-none-eabi-size"
) else (
    echo [INFO] arm-none-eabi-gcc non trouve dans le PATH, recherche dans STM32CubeIDE...
    set "TOOLROOT="

    REM Recherche en deux etapes (un seul wildcard par niveau, plus fiable sous cmd.exe)
    for /d %%A in ("C:\ST\STM32CubeIDE_*") do (
        for /d %%B in ("%%A\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*") do (
            if exist "%%B\tools\bin\arm-none-eabi-gcc.exe" set "TOOLROOT=%%B\tools\bin"
        )
    )

    REM Filet de securite : chemin exact connu, si la recherche generique echoue
    if "!TOOLROOT!"=="" (
        if exist "C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin\arm-none-eabi-gcc.exe" (
            set "TOOLROOT=C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin"
        )
    )

    if "!TOOLROOT!"=="" (
        echo [ERREUR] Impossible de trouver arm-none-eabi-gcc.exe automatiquement.
        echo Cherche-le a la main dans C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\
        echo puis modifie la ligne TOOLROOT de ce script avec le bon chemin.
        exit /b 1
    )
    set "GCC=!TOOLROOT!\arm-none-eabi-gcc.exe"
    set "SIZE=!TOOLROOT!\arm-none-eabi-size.exe"
    echo [INFO] Toolchain trouvee : !TOOLROOT!
)

if not exist obj mkdir obj
if not exist build mkdir build

set "INCLUDES=-ICore/Inc -IDrivers/STM32F4xx_HAL_Driver/Inc -IDrivers/CMSIS/Include -IDrivers/CMSIS/Device/ST/STM32F4xx/Include"
set "DEFS=-DSTM32F407xx -DUSE_HAL_DRIVER"
set "CFLAGS=-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -std=gnu11 -O0 -g -Wall %DEFS% %INCLUDES%"

echo.
echo === Compilation des fichiers C ===
set FAIL=0

for %%f in (Core\Src\*.c) do (
    echo   %%f
    "%GCC%" %CFLAGS% -c "%%f" -o "obj\%%~nf.o"
    if errorlevel 1 set FAIL=1
)

for %%f in (Drivers\STM32F4xx_HAL_Driver\Src\*.c) do (
    echo   %%f
    "%GCC%" %CFLAGS% -c "%%f" -o "obj\%%~nf.o"
    if errorlevel 1 set FAIL=1
)

echo   Drivers\CMSIS\Device\ST\STM32F4xx\Source\Templates\system_stm32f4xx.c
"%GCC%" %CFLAGS% -c "Drivers\CMSIS\Device\ST\STM32F4xx\Source\Templates\system_stm32f4xx.c" -o "obj\system_stm32f4xx.o"
if errorlevel 1 set FAIL=1

if %FAIL%==1 (
    echo.
    echo [ERREUR] La compilation a echoue. Regarde les messages ci-dessus.
    exit /b 1
)

echo.
echo === Assemblage du demarrage (startup) ===
"%GCC%" -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -c Startup\startup_stm32f407xx.s -o obj\startup.o
if errorlevel 1 (
    echo [ERREUR] Echec de l'assemblage du startup.
    exit /b 1
)

echo.
echo === Edition de liens ===
set "OBJS="
for %%O in (obj\*.o) do set "OBJS=!OBJS! "%%O""

"%GCC%" -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard --specs=nano.specs -u _printf_float -Wl,--gc-sections -TSTM32F407VGTX_FLASH.ld !OBJS! -o build\sonde_temperature.elf
if errorlevel 1 (
    echo [ERREUR] Echec du link.
    exit /b 1
)

echo.
echo === SUCCES ===
"%SIZE%" build\sonde_temperature.elf
echo.
echo Fichier genere : build\sonde_temperature.elf
echo Utilise ce chemin dans sim\stm32_tmp102.resc (variable $bin)

endlocal
