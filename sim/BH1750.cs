//
// BH1750.cs - modele minimal du capteur de luminosite BH1750 pour Renode.
//
// Protocole reel : ecriture d'un octet de commande (power-on 0x01, puis
// mode continu haute resolution 0x10), lecture de 2 octets big-endian,
// lux = raw / 1.2. C'est exactement le format que decode
// firmware/Core/Src/bh1750.c.
//
// Chargement : voir sim/stm32_tmp102.resc (commande include).
// Reglage en direct depuis le moniteur Renode :
//   i2c1.sensorBh1750 Lux 500
//
using System;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.I2C;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class BH1750 : II2CPeripheral
    {
        public BH1750()
        {
            Lux = 500.0;
        }

        public void Write(byte[] data)
        {
            if (data.Length == 0)
            {
                this.Log(LogLevel.Warning, "BH1750: ecriture vide recue");
                return;
            }
            // Un seul octet de commande (power-on ou mode) : on ne
            // decode pas le detail, on repond toujours avec la
            // derniere valeur de luminosite reglee.
            lastCommand = data[0];
            readByteIndex = 0;
        }

        public byte[] Read(int count)
        {
            var raw16 = LuxToRaw16(Lux);
            var msb = (byte)((raw16 >> 8) & 0xFF);
            var lsb = (byte)(raw16 & 0xFF);
            var regBytes = new byte[] { msb, lsb };

            // Meme precaution que pour TMP102.cs : Read() est appelee
            // une fois PAR OCTET, pas une seule fois pour toute la
            // transaction -- il faut donc suivre un index qui avance.
            var result = new byte[count];
            for (int i = 0; i < count; i++)
            {
                int idx = readByteIndex + i;
                result[i] = (idx < regBytes.Length) ? regBytes[idx] : (byte)0x00;
            }
            readByteIndex += count;
            return result;
        }

        public void FinishTransmission()
        {
            readByteIndex = 0;
        }

        public void Reset()
        {
            readByteIndex = 0;
            lastCommand = 0;
        }

        public double Lux
        {
            get => lux;
            set
            {
                if (value < 0.0 || value > (65535.0 / 1.2))
                {
                    this.Log(LogLevel.Warning, "BH1750: {0} lx hors plage, ignore", value);
                    return;
                }
                lux = value;
                this.Log(LogLevel.Warning, "BH1750: Lux reglee a {0}", lux);
            }
        }

        private static ushort LuxToRaw16(double lux)
        {
            var raw = (int)Math.Round(lux * 1.2);
            if (raw > 65535) raw = 65535;
            if (raw < 0) raw = 0;
            return (ushort)raw;
        }

        private double lux;
        private byte lastCommand;
        private int readByteIndex;
    }
}
