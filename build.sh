#!/bin/bash
set -e
cd firmware

INCLUDES="-ICore/Inc -IDrivers/STM32F4xx_HAL_Driver/Inc -IDrivers/CMSIS/Include -IDrivers/CMSIS/Device/ST/STM32F4xx/Include"
DEFS="-DSTM32F407xx -DUSE_HAL_DRIVER"
CFLAGS="-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -std=gnu11 -O0 -g -Wall $DEFS $INCLUDES"

mkdir -p obj build

for f in Core/Src/*.c Drivers/STM32F4xx_HAL_Driver/Src/*.c Drivers/CMSIS/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c; do
  base=$(basename "$f" .c)
  arm-none-eabi-gcc $CFLAGS -c "$f" -o "obj/$base.o"
done

arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
  -c Startup/startup_stm32f407xx.s -o obj/startup.o

arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard \
  --specs=nano.specs -u _printf_float -Wl,--gc-sections -TSTM32F407VGTX_FLASH.ld \
  obj/*.o -o build/sonde_temperature.elf

echo "=== SUCCES ==="
arm-none-eabi-size build/sonde_temperature.elf
