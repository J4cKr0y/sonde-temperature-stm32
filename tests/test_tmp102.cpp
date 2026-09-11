#define CATCH_CONFIG_MAIN
#include "vendor/catch.hpp"

extern "C" {
#include "tmp102.h"
#include "debounce.h"
}

TEST_CASE("tmp102_raw_to_celsius: valeurs positives", "[tmp102]")
{
    /* Exemples issus de la datasheet TMP102 (Texas Instruments) */
    REQUIRE(tmp102_raw_to_celsius(0x1900) == Approx(25.0f).margin(0.001f));
    REQUIRE(tmp102_raw_to_celsius(0x0000) == Approx(0.0f).margin(0.001f));
    REQUIRE(tmp102_raw_to_celsius(0x7FF0) == Approx(127.9375f).margin(0.001f));
}

TEST_CASE("tmp102_raw_to_celsius: valeurs négatives (complément à 2)", "[tmp102]")
{
    REQUIRE(tmp102_raw_to_celsius(0xFFF0) == Approx(-0.0625f).margin(0.001f));
    REQUIRE(tmp102_raw_to_celsius(0xC900) == Approx(-55.0f).margin(0.001f));
}

TEST_CASE("tmp102_format_uart_frame: formatage nominal", "[uart]")
{
    char buf[32];
    size_t len = tmp102_format_uart_frame(21.5625f, buf, sizeof(buf));

    REQUIRE(len > 0);
    REQUIRE(std::string(buf, len) == "T=21.56C\r\n");
}

TEST_CASE("tmp102_format_uart_frame: buffer trop petit renvoie 0", "[uart]")
{
    char buf[4];
    size_t len = tmp102_format_uart_frame(21.56f, buf, sizeof(buf));
    REQUIRE(len == 0);
}

TEST_CASE("tmp102_format_uart_frame: pointeur NULL renvoie 0", "[uart]")
{
    REQUIRE(tmp102_format_uart_frame(21.56f, nullptr, 32) == 0);
}

TEST_CASE("debounce: ignore les rebonds rapides", "[debounce]")
{
    debounce_t db;
    debounce_init(&db, false);

    /* rebonds successifs avant la fin de la fenêtre de stabilité */
    REQUIRE(debounce_update(&db, true, 0)   == false);
    REQUIRE(debounce_update(&db, false, 2)  == false);
    REQUIRE(debounce_update(&db, true, 5)   == false);
    REQUIRE(debounce_update(&db, true, 10)  == false); /* < 20ms depuis le dernier changement */

    /* état stable après DEBOUNCE_STABLE_MS */
    REQUIRE(debounce_update(&db, true, 26)  == true);
}

TEST_CASE("debounce: pas de faux front si retour à l'état initial", "[debounce]")
{
    debounce_t db;
    debounce_init(&db, false);

    debounce_update(&db, true, 0);
    /* rebondit puis revient à false avant stabilisation */
    bool changed = debounce_update(&db, false, 5);
    REQUIRE(changed == false);
}
