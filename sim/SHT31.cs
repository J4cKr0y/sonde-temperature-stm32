//
// SHT31.cs - modele minimal du capteur d'humidite/temperature SHT31 pour
// Renode. Cote firmware, seule l'humidite est utilisee (le TMP102 fournit
// deja la temperature) -- mais le modele expose aussi une temperature
// propre, par realisme (un vrai SHT31 mesure toujours les deux).
//
// Protocole reel : commande 2 octets (ex: 0x24 0x00), puis lecture de 6
// octets [tempMSB, tempLSB, tempCRC, humMSB, humLSB, humCRC]. Le CRC
// n'est pas verifie ici (simplification assumee, comme pour le TMP102).
//
// Chargement : voir sim/stm32_tmp102.resc (commande include).
// Reglage en direct depuis le moniteur Renode :
//   i2c1.sensorSht31 Humidity 65
//
using System;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.I2C;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class SHT31 : II2CPeripheral
    {
        public SHT31()
        {
            Temperature = 23.0;
            Humidity = 50.0;
        }

        public void Write(byte[] data)
        {
            // Commande de mesure (2 octets, ex: 0x24 0x00) : on ne
            // decode pas le detail, on repond toujours avec les
            // valeurs courantes.
            readByteIndex = 0;
        }

        public byte[] Read(int count)
        {
            var regBytes = BuildMeasurementBytes();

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
        }

        public double Temperature
        {
            get => temperature;
            set
            {
                if (value < -40.0 || value > 125.0)
                {
                    this.Log(LogLevel.Warning, "SHT31: {0}C hors plage, ignore", value);
                    return;
                }
                temperature = value;
            }
        }

        public double Humidity
        {
            get => humidity;
            set
            {
                if (value < 0.0 || value > 100.0)
                {
                    this.Log(LogLevel.Warning, "SHT31: {0}% hors plage, ignore", value);
                    return;
                }
                humidity = value;
                this.Log(LogLevel.Warning, "SHT31: Humidity reglee a {0}", humidity);
            }
        }

        private byte[] BuildMeasurementBytes()
        {
            var rawTemp = (ushort)Math.Round((temperature + 45.0) / 175.0 * 65535.0);
            var rawHum = (ushort)Math.Round(humidity / 100.0 * 65535.0);

            return new byte[]
            {
                (byte)((rawTemp >> 8) & 0xFF),
                (byte)(rawTemp & 0xFF),
                0x00, // CRC temperature non verifie (simplification)
                (byte)((rawHum >> 8) & 0xFF),
                (byte)(rawHum & 0xFF),
                0x00, // CRC humidite non verifie (simplification)
            };
        }

        private double temperature;
        private double humidity;
        private int readByteIndex;
    }
}
