#pragma once

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include <initializer_list>
#include "symbols.hpp"
#include "i2c.hpp"
#include "logger.hpp"

namespace screen
{
    enum class DATA_COMMAND
    {
        COMMAND = 0,
        GRAPHIC_DATA = 1,
    };

    struct EditRange
    {
        uint8_t startPage = 0;
        uint8_t endPage = 0;
        uint8_t startCol = 0;
        uint8_t endCol = 0;
        const uint8_t *data;
    };

    enum class DirectionFromX
    {
        RIGHT,
        LEFT,
        CENTER,
    };

    enum class BarDirection
    {
        UP,
        DOWN,
        LEFT,
        RIGHT,
    };

    enum class BarScale
    {
        LINEAR,
        LOGARITHMIC,
    };

    // Вертикальне вирівнювання вмісту в межах його зони.
    enum class VerticalAlign
    {
        TOP,
        CENTER,
        BOTTOM,
    };

    // Значення, яке повертається, якщо створити поле/bar не вдалося.
    constexpr uint8_t NOT_SET = 0xFF;

    class ScreenHandler
    {
    public:
        explicit ScreenHandler(i2c::I2CHandler &bus);
        void init();
        esp_err_t sendCommand(std::initializer_list<uint8_t> bytes);
        void updateVirtualScreen(symbols::Rect rect, int16_t startX, uint8_t startY);
        void clearRegion(uint8_t startX, uint8_t startY, uint8_t width, uint8_t height);
        void fillRegion(uint8_t startX, uint8_t startY, uint8_t width, uint8_t height);
        void clearScreen();
        void sendUpdates();
        i2c::Status getStatus() const;

    private:
        static constexpr uint8_t PAGE_COUNT = 8;
        static constexpr uint8_t COL_COUNT = 128;
        static constexpr uint8_t MAX_RANGE_COUNT = 10;
        static constexpr uint8_t RANGE_COUNT_TO_COMBINE_INTO_SINGLE = 10;

        static constexpr uint8_t UNCHANGED_PAGE_COUNT_TO_SEPARATE = 2;
        static constexpr uint8_t UNCHANGED_COL_COUNT_TO_SEPARATE = 8;

        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;

        static constexpr uint8_t CMD_SET_MUX_RATIO = 0xA8;
        static constexpr uint8_t CMD_DISPLAY_OFFSET = 0xD3;
        static constexpr uint8_t CMD_SET_DISPLAY_START_LINE = 0x40;
        static constexpr uint8_t CMD_SET_SEGMENT_REMAP = 0xA1;             // 0xA0 - звичайний, 0xA1 - перевернутий
        static constexpr uint8_t CMD_SET_COM_OUTPUT_SCAN_DIRECTION = 0xC8; // 0xC8 - вертикальний переворот, 0xC0 - звичайний
        static constexpr uint8_t CMD_COM_PINS_HARDWARE_CONFIG = 0xDA;      // 0x02 або 0x12
        static constexpr uint8_t CMD_CONTRAST_CONTROL = 0x81;
        static constexpr uint8_t CMD_DISABLE_ENTIRE_DISPLAY_ON = 0xA4;
        static constexpr uint8_t CMD_SET_NORMAL_DISPLAY = 0xA6;
        static constexpr uint8_t CMD_SET_OSC_FREQUENCY = 0xD5;
        static constexpr uint8_t CMD_ENABLE_CHARGE_PUMP_REGULATOR = 0x8D;
        static constexpr uint8_t CMD_DISPLAY_ON = 0xAF;
        static constexpr uint8_t CMD_DISPLAY_OFF = 0xAE;

        bool isDirty_ = false;
        uint8_t firstDirtyPage_ = NOT_SET;
        uint8_t lastDirtyPage_ = NOT_SET;
        uint8_t firstDirtyCol_ = NOT_SET;
        uint8_t lastDirtyCol_ = NOT_SET;

        i2c::I2CDevice device_;
        // Чи вдалося зареєструвати пристрій на шині та виконати ініціалізацію.
        bool initialized_ = false;
        i2c::Status status_ = i2c::Status::UNKNOWN;
        uint8_t errorCount_ = 0;
        uint8_t screenBuf_[PAGE_COUNT][COL_COUNT] = {};
        uint8_t virtualBuf_[PAGE_COUNT][COL_COUNT] = {};
        bool dirty_[PAGE_COUNT][COL_COUNT] = {};

        uint8_t rangeDataBuf_[PAGE_COUNT * COL_COUNT];
        size_t rangeDataOffset_ = 0;

        SemaphoreHandle_t mutex_ = nullptr;

        void compareChanges();
        // Передає дані на дисплей та оновлює стан доступності модуля.
        esp_err_t transmitToDevice(const uint8_t *data, size_t size);
        void generateRangesToUpdate(EditRange *ranges, uint8_t *count);
        logger::Logger log_{"SCREEN", logger::LogLevel::ERRORS};
    };
} // screen

namespace field
{
    uint8_t buildText(const char *text, symbols::Rect *out, size_t maxCount, symbols::Size size);

    class Field
    {
    public:
        Field(screen::ScreenHandler &screen, uint8_t x, uint8_t y, uint8_t width, uint8_t height, screen::DirectionFromX direction = screen::DirectionFromX::RIGHT, screen::VerticalAlign valign = screen::VerticalAlign::TOP);
        void draw(const symbols::Rect *items, size_t count) const;

    private:
        static constexpr uint8_t GAP = 1;

        screen::ScreenHandler &screen_;
        uint8_t x_;
        uint8_t y_;
        uint8_t width_;
        uint8_t height_;
        screen::DirectionFromX directionFromX_;
        screen::VerticalAlign verticalAlign_;

        uint8_t startFor(uint8_t width) const;
        static uint8_t contentWidth(const symbols::Rect *items, size_t count);
        uint8_t alignedY(int itemHeight) const;
    };
}

namespace bar
{
    // Напрямок заповнення бару.
    enum class BarDirection
    {
        // Бар заповнюється по вертикалі: вгору або вниз.
        // Довжина заливки - це height, товщина - width.
        UP,
        DOWN,
        // Бар заповнюється по горизонталі: вліво або вправо.
        // Довжина заливки - це width, товщина - height.
        LEFT,
        RIGHT,
    };

    // Шкала відображення значення у висоту бару.
    enum class BarScale
    {
        // fill = (value - min) / (max - min) * height
        LINEAR,
        // fill = log1p(value - min) / log1p(max - min) * height.
        // Нуль завжди дає нульову висоту, розподіл рівномірний по десятковим порядкам.
        LOGARITHMIC,
    };

    class Bar
    {
    public:
        Bar(screen::ScreenHandler &screen, uint8_t x, uint8_t y, uint8_t width, uint8_t height,
            int32_t minValue, int32_t maxValue,
            BarDirection direction = BarDirection::RIGHT, BarScale scale = BarScale::LINEAR);

        void drawFrame() const;
        void update(int32_t value) const;

    private:
        uint8_t innerX() const;
        uint8_t innerY() const;
        uint8_t innerW() const;
        uint8_t innerH() const;
        uint8_t fillLength(int32_t value, uint8_t inner) const;

        screen::ScreenHandler &screen_;
        uint8_t x_;
        uint8_t y_;
        uint8_t width_;
        uint8_t height_;
        int32_t minValue_, maxValue_;
        BarDirection direction_;
        BarScale scale_;
    };
}