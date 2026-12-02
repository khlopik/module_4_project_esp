#pragma once

#include <stdio.h>
#include "helpers.hpp"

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

    enum class Size
    {
        SMALL,
        LARGE,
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
        .mask = nullptr,
    };

    const uint8_t dot8Data[4] = {
        0x00,
        0x30,
        0x30,
        0x00,
    };
    inline constexpr Rect dot8Rect = {
        .width = 4,
        .height = 8,
        .data = dot8Data,
        .mask = nullptr,
    };

    constexpr uint8_t minusData[16] = {
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x01,
        0x01,
        0x01,
        0x01,
        0x01,
        0x01,
        0x01,
    };
    inline constexpr Rect minusRect = {
        .width = 8,
        .height = 16,
        .data = minusData,
        .mask = nullptr,
    };

    constexpr uint8_t minus8Data[6] = {
        0x00,
        0x08,
        0x08,
        0x08,
        0x08,
        0x08,
    };
    inline constexpr Rect minus8Rect = {
        .width = 6,
        .height = 8,
        .data = minus8Data,
        .mask = nullptr,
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
        .mask = nullptr,
    };

    constexpr uint8_t colon8[6] = {
         0x00, 0x00, 0x36, 0x36, 0x00, 0x00,
    };
    inline constexpr Rect colon8Rect = {
        .width = 6,
        .height = 8,
        .data = colon8,
        .mask = nullptr,
    };

    constexpr uint8_t degree[4] = {
        0b00001100, 0b00010010, 0b00010010, 0b00001100};
    inline constexpr Rect degreeRect = {
        .width = 4,
        .height = 8,
        .data = degree,
        .mask = nullptr,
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
        .mask = nullptr,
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
        .mask = nullptr,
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
        .mask = nullptr,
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
        .mask = nullptr,
    };

    constexpr uint8_t lightnessIconData[28] = {
        0b00100000,
        0b00100000,
        0b00000010,
        0b11100100,
        0b00010000,
        0b00001000,
        0b00001011,
        0b00001000,
        0b00001000,
        0b00010000,
        0b11100100,
        0b00000010,
        0b00100000,
        0b00100000,
        0,
        0,
        0,
        0b00000001,
        0b00000110,
        0b00111000,
        0b01010000,
        0b01010000,
        0b00111000,
        0b00000110,
        0b00000001,
        0,
        0,
        0,
    };
    constexpr Rect lightnessIconRect = {
        .width = 14,
        .height = 16,
        .data = lightnessIconData,
        .mask = nullptr,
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
        .mask = nullptr,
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

    const uint8_t digits6x8[10][8] = {
        {0x00, 0x3E, 0x51, 0x49, 0x45, 0x3E}, // 0
        {0x00, 0x00, 0x42, 0x7F, 0x40, 0x00}, // 1
        {0x00, 0x42, 0x61, 0x51, 0x49, 0x46}, // 2
        {0x00, 0x21, 0x41, 0x45, 0x4B, 0x31}, // 3
        {0x00, 0x18, 0x14, 0x12, 0x7F, 0x10}, // 4
        {0x00, 0x27, 0x45, 0x45, 0x45, 0x39}, // 5
        {0x00, 0x3C, 0x4A, 0x49, 0x49, 0x30}, // 6
        {0x00, 0x01, 0x71, 0x09, 0x05, 0x03}, // 7
        {0x00, 0x36, 0x49, 0x49, 0x49, 0x36}, // 8
        {0x00, 0x06, 0x49, 0x49, 0x29, 0x1E},
    };

    inline Rect getDigitRect(uint8_t digit, Size size = Size::LARGE)
    {
        while (digit > 9)
        {
            digit /= 10;
        }

        if (size == Size::SMALL)
        {
            return Rect{
                .width = 6,
                .height = 8,
                .data = digits6x8[digit],
                .mask = nullptr,
            };
        }
        else
        {
            return Rect{
                .width = 8,
                .height = 16,
                .data = digits[digit],
                .mask = nullptr,
            };
        }
    }

    inline Rect getHLineRect(uint8_t *data, uint8_t width, uint8_t height, uint8_t topY)
    {
        uint8_t buffItem = helpers::maskLowOnes(height - 1) << topY;
        for (uint8_t i = 0; i < width; ++i)
        {
            data[i] = buffItem;
        }
        return Rect{
            .width = width,
            .height = 8,
            .data = data,
            .mask = data,
        };
    }

    inline Rect getVLineRect(uint8_t *data, uint8_t width, uint8_t height)
    {
        ESP_LOGI("SYMBOLS", "== getVLineRect() ==");
        uint8_t lastPage = (height - 1) / 8;
        for (uint8_t page = 0; page <= lastPage; ++page)
        {
            ESP_LOGI("SYMBOLS", "page: %d", page);
            uint8_t buffItem;
            if (page == lastPage && height % 8 != 0)
            {
                buffItem = helpers::maskLowOnes(height % 8 - 1);
            }
            else
            {
                buffItem = 0b11111111;
            }
            ESP_LOGI("SYMBOLS", "buffItem: %d", buffItem);
            helpers::printBinary(buffItem, "buffItem");
            for (uint8_t col = 0; col < width; ++col)
            {
                data[col + page * width] = buffItem;
            }
        }

        return Rect{
            .width = width,
            .height = static_cast<uint8_t>((lastPage + 1) * 8),
            .data = data,
            .mask = data,
        };
    }

    inline Rect getVGapRect(uint8_t *data, uint8_t width, uint8_t height)
    {
        for (uint8_t i = 0; i < width; ++i)
        {
            for (uint8_t j = 0; j < height / 8; ++j)
            {
                data[i + j * width] = 0;
            }
        }
        return Rect{
            .width = width,
            .height = height,
            .data = data,
            .mask = nullptr,
        };
    }
}