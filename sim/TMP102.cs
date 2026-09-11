//
// TMP102.cs — modèle minimal du capteur de température TMP102 pour Renode.
//
// Renode ne fournit pas de modèle TMP102 natif ; celui-ci est écrit
// spécifiquement pour ce projet, en suivant le vrai protocole du composant
// (registre pointeur 0x00 = température, 12 bits, complément à 2,
// résolution 0.0625°C/LSB, justifié à gauche dans 16 bits) — c'est
// exactement le format que décode firmware/Core/Src/tmp102.c.
//
// Chargement : voir sim/stm32_tmp102.resc (commande `include`).
// Une fois chargé, la température se règle en direct depuis le moniteur
// Renode avec :   sensorTmp102 Temperature 28.5
//
using System;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.I2C;

namespace Antmicro.Renode.Peripherals.Sensors
{
    public class TMP102 : II2CPeripheral
    {
        public TMP102()
        {
            Temperature = 23.0;
        }

        public void Write(byte[] data)
        {
            if (data.Length == 0)
            {
                this.Log(LogLevel.Warning, "TMP102: écriture vide reçue");
                return;
            }
            // Le premier octet écrit sélectionne le registre (comme sur le vrai composant).
            pointer = data[0];
            // Nouvelle sélection de registre : on repart du premier octet.
            readByteIndex = 0;
        }

        public byte[] Read(int count)
        {
            if (pointer == 0x00)
            {
                var raw16 = CelsiusToRaw16(Temperature);
                var msb = (byte)((raw16 >> 8) & 0xFF);
                var lsb = (byte)(raw16 & 0xFF);
                var regBytes = new byte[] { msb, lsb };

                // BUG CORRIGE : cette methode est appelee une fois PAR OCTET
                // (pas une seule fois pour toute la transaction). Il faut donc
                // suivre un index qui avance a chaque appel, sinon on renvoie
                // toujours le meme premier octet (c'etait le bug : le MSB
                // etait renvoye deux fois, jamais le LSB, faussant le calcul
                // de temperature).
                var result = new byte[count];
                for (int i = 0; i < count; i++)
                {
                    int idx = readByteIndex + i;
                    result[i] = (idx < regBytes.Length) ? regBytes[idx] : (byte)0x00;
                }
                readByteIndex += count;
                return result;
            }
            // Registres non modelises (config, T_LOW, T_HIGH) : on renvoie des zeros.
            return new byte[Math.Max(1, count)];
        }

        public void FinishTransmission()
        {
            // Le vrai TMP102 revient au registre température par défaut
            // après une transaction — simplification suffisante ici,
            // cohérente avec l'usage fait par le firmware (lecture seule).
            pointer = 0x00;
            readByteIndex = 0;
        }

        public void Reset()
        {
            pointer = 0x00;
            readByteIndex = 0;
        }

        public double Temperature
        {
            get => temperature;
            set
            {
                if (value < -40.0 || value > 125.0)
                {
                    this.Log(LogLevel.Warning, "TMP102: {0}°C hors plage (-40..125), ignoré", value);
                    return;
                }
                temperature = value;
                // DEBUG : confirme que le setter est bien atteint et avec
                // quelle valeur, pour lever le doute sur la reception de
                // la commande depuis le moniteur.
                this.Log(LogLevel.Warning, "TMP102: Temperature reglee a {0}", temperature);
            }
        }

        private static ushort CelsiusToRaw16(double celsius)
        {
            var raw12 = (int)Math.Round(celsius / 0.0625);
            if (raw12 > 2047) raw12 = 2047;
            if (raw12 < -2048) raw12 = -2048;
            var raw12u = raw12 & 0xFFF;
            return (ushort)((raw12u << 4) & 0xFFFF);
        }

        private double temperature;
        private byte pointer;
        private int readByteIndex;
    }
}
