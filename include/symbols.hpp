#pragma once

#include <stdio.h>

namespace symbols
{
    constexpr uint8_t GAP = 1;

    struct Rect
    {
        uint8_t width;
        uint8_t height;
        const uint8_t *data;
        const uint8_t *mask;

        uint16_t size() const
        {
            return width * (height / 8);
        }
    };

    constexpr uint8_t dotData[8] = {
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x30,
        0x30,
        0x00,
    };
    inline constexpr Rect dotRect = {
        .width = 4,
        .height = 16,
        .data = dotData,
    };

    constexpr uint8_t plusData[16] = {
        0x00,
        0x00,
        0x00,
        0xF0,
        0x00,
        0x00,
        0x00,
        0x00,
        0x01,
        0x01,
        0x01,
        0x1F,
        0x01,
        0x01,
        0x01,
        0x00,
    };
    inline constexpr Rect plusRect = {
        .width = 8,
        .height = 16,
        .data = plusData,
    };

    constexpr uint8_t degree[4] = {
        0b00001100, 0b00010010, 0b00010010, 0b00001100};
    inline constexpr Rect degreeRect = {
        .width = 4,
        .height = 8,
        .data = degree,
    };

    constexpr uint8_t letterC[16] = {
        0xC0,
        0x30,
        0x08,
        0x08,
        0x08,
        0x08,
        0x38,
        0x00,
        0x07,
        0x18,
        0x20,
        0x20,
        0x20,
        0x10,
        0x08,
        0x00,
    };
    inline constexpr Rect letterCRect = {
        .width = 8,
        .height = 16,
        .data = letterC,
    };

    constexpr uint8_t percentData[16] = {
        0xF0,
        0x08,
        0xF0,
        0x00,
        0xE0,
        0x18,
        0x00,
        0x00,
        0x00,
        0x21,
        0x1C,
        0x03,
        0x1E,
        0x21,
        0x1E,
        0x00,
    };
    inline constexpr Rect percendRect = {
        .width = 8,
        .height = 16,
        .data = percentData,
    };
    constexpr uint8_t temperatureIconData[14] = {
        0,
        0b11111110,
        0b00000001,
        0b11111001,
        0b00000001,
        0b11111110,
        0b01010100,
        0b00011110,
        0b00100001,
        0b00101100,
        0b00101111,
        0b00101100,
        0b00100001,
        0b00011110,
    };
    inline constexpr Rect temperatureIconRect = {
        .width = 7,
        .height = 16,
        .data = temperatureIconData,
    };

    constexpr uint8_t humidityIconData[20] = {
        0,
        0b11100000,
        0b00010000,
        0b00001100,
        0b00000010,
        0b00000010,
        0b00001100,
        0b00010000,
        0b11100000,
        0,
        0b00000111,
        0b00011000,
        0b00100000,
        0b00100000,
        0b01000000,
        0b01001000,
        0b00101000,
        0b00100110,
        0b00011000,
        0b00000111,
    };
    inline constexpr Rect humidityIconRect = {
        .width = 10,
        .height = 16,
        .data = humidityIconData,
    };

    constexpr uint8_t pressureIconData[] = {
        0,
        0b10000000,
        0,
        0,
        0b11111110,
        0,
        0,
        0b10000000,
        0,
        0b01000000,
        0b01000000,
        0b01000011,
        0b01000100,
        0b01001111,
        0b01000100,
        0b01000011,
        0b01000000,
        0b01000000,
    };
    inline constexpr Rect pressureIconRect = {
        .width = 9,
        .height = 16,
        .data = pressureIconData,
    };

    const uint8_t digits[10][16] = {
        {0x00, 0xE0, 0x10, 0x08, 0x08, 0x10, 0xE0, 0x00, 0x00, 0x0F, 0x10, 0x20, 0x20, 0x10, 0x0F, 0x00}, // 0 16
        {0x00, 0x10, 0x10, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x20, 0x3F, 0x20, 0x20, 0x00, 0x00}, // 1 17
        {0x00, 0x70, 0x08, 0x08, 0x08, 0x88, 0x70, 0x00, 0x00, 0x30, 0x28, 0x24, 0x22, 0x21, 0x30, 0x00}, // 2 18
        {0x00, 0x30, 0x08, 0x88, 0x88, 0x48, 0x30, 0x00, 0x00, 0x18, 0x20, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 3 19
        {0x00, 0x00, 0xC0, 0x20, 0x10, 0xF8, 0x00, 0x00, 0x00, 0x07, 0x04, 0x24, 0x24, 0x3F, 0x24, 0x00}, // 4 20
        {0x00, 0xF8, 0x08, 0x88, 0x88, 0x08, 0x08, 0x00, 0x00, 0x19, 0x21, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 5 21
        {0x00, 0xE0, 0x10, 0x88, 0x88, 0x18, 0x00, 0x00, 0x00, 0x0F, 0x11, 0x20, 0x20, 0x11, 0x0E, 0x00}, // 6 22
        {0x00, 0x38, 0x08, 0x08, 0xC8, 0x38, 0x08, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00}, // 7 23
        {0x00, 0x70, 0x88, 0x08, 0x08, 0x88, 0x70, 0x00, 0x00, 0x1C, 0x22, 0x21, 0x21, 0x22, 0x1C, 0x00}, // 8 24
        {0x00, 0xE0, 0x10, 0x08, 0x08, 0x10, 0xE0, 0x00, 0x00, 0x00, 0x31, 0x22, 0x22, 0x11, 0x0F, 0x00}, // 9 25
    };

    inline Rect getDigitRect(uint8_t digit)
    {
        while (digit > 9)
        {
            digit /= 10;
        }

        return Rect{
            .width = 8,
            .height = 16,
            .data = digits[digit],
        };
    }
}