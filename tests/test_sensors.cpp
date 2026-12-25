#include "vendor/catch.hpp"
#include <string>

extern "C" {
#include "sht31.h"
#include "bh1750.h"
}

TEST_CASE("sht31_raw_to_humidity_percent: bornes et milieu", "[sht31]")
{
    REQUIRE(sht31_raw_to_humidity_percent(0x0000) == Approx(0.0f).margin(0.001f));
    REQUIRE(sht31_raw_to_humidity_percent(0xFFFF) == Approx(100.0f).margin(0.001f));
    REQUIRE(sht31_raw_to_humidity_percent(0x8000) == Approx(50.0f).margin(0.01f));
}

TEST_CASE("sht31_raw_to_humidity_percent: valeur typique", "[sht31]")
{
    /* 65% -> 0.65 * 65535 = 42597.75, arrondi 42598 */
    REQUIRE(sht31_raw_to_humidity_percent(42598) == Approx(65.0f).margin(0.01f));
}

TEST_CASE("sht31_format_uart_frame: formatage nominal", "[sht31][uart]")
{
    char buf[32];
    size_t len = sht31_format_uart_frame(45.0f, buf, sizeof(buf));

    REQUIRE(len > 0);
    REQUIRE(std::string(buf, len) == "H=45.00%\r\n");
}

TEST_CASE("sht31_format_uart_frame: buffer trop petit renvoie 0", "[sht31][uart]")
{
    char buf[4];
    REQUIRE(sht31_format_uart_frame(45.0f, buf, sizeof(buf)) == 0);
}

TEST_CASE("sht31_format_uart_frame: pointeur NULL renvoie 0", "[sht31][uart]")
{
    REQUIRE(sht31_format_uart_frame(45.0f, nullptr, 32) == 0);
}

TEST_CASE("bh1750_raw_to_lux: valeurs de reference", "[bh1750]")
{
    REQUIRE(bh1750_raw_to_lux(0) == Approx(0.0f).margin(0.001f));
    REQUIRE(bh1750_raw_to_lux(120) == Approx(100.0f).margin(0.01f));  /* 120 / 1.2 */
    REQUIRE(bh1750_raw_to_lux(600) == Approx(500.0f).margin(0.01f));  /* 600 / 1.2 */
}

TEST_CASE("bh1750_raw_to_lux: valeur maximale du registre", "[bh1750]")
{
    /* 65535 / 1.2 = 54612.5 lux : borne haute theorique du capteur */
    REQUIRE(bh1750_raw_to_lux(0xFFFF) == Approx(54612.5f).margin(0.1f));
}

TEST_CASE("bh1750_format_uart_frame: formatage nominal", "[bh1750][uart]")
{
    char buf[32];
    size_t len = bh1750_format_uart_frame(320.0f, buf, sizeof(buf));

    REQUIRE(len > 0);
    REQUIRE(std::string(buf, len) == "L=320lx\r\n");
}

TEST_CASE("bh1750_format_uart_frame: arrondi a l'entier", "[bh1750][uart]")
{
    char buf[32];
    size_t len = bh1750_format_uart_frame(320.6f, buf, sizeof(buf));

    REQUIRE(len > 0);
    REQUIRE(std::string(buf, len) == "L=321lx\r\n");
}

TEST_CASE("bh1750_format_uart_frame: buffer trop petit renvoie 0", "[bh1750][uart]")
{
    char buf[4];
    REQUIRE(bh1750_format_uart_frame(320.0f, buf, sizeof(buf)) == 0);
}

TEST_CASE("bh1750_format_uart_frame: pointeur NULL renvoie 0", "[bh1750][uart]")
{
    REQUIRE(bh1750_format_uart_frame(320.0f, nullptr, 32) == 0);
}
