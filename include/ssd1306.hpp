#pragma once

#include <stdio.h>
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include <initializer_list>
#include "symbols.hpp"
#include "i2c.hpp"
#include "logger.hpp"

namespace
{
    const uint8_t up = 0b00000001;
    const uint8_t down = 0b10000000;
    const uint8_t upDown = 0b10000001;
    constexpr uint8_t frame[6][18] = {
        {0b01111001, up, upDown, upDown, down, down, up, up, upDown, upDown, down, down, up, up, upDown, upDown, down, 0b10011110},
        {0b00111100, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0b00111100},
        {0b10011110, down, upDown, upDown, up, up, down, down, upDown, upDown, up, up, down, down, upDown, upDown, up, 0b01111001},
        {0b11001111, down, down, up, up, upDown, upDown, down, down, up, up, upDown, upDown, down, down, up, up, 0b11110011},
        {0b11100111, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, upDown, upDown, upDown, 0, 0, upDown, 0b11100111},
        {0b11110011, up, up, down, down, upDown, upDown, up, up, down, down, upDown, upDown, up, up, down, down, 0b11001111},
    };

} // namespace

namespace ssd1306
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
    };

    struct ValueFieldConfig
    {
        uint8_t startX = 0;
        uint8_t startY = 0;
        bool showDecimals = false;
        bool showSign = false;
        uint8_t decimalPlaces = 1;
        uint8_t intDigits = 0;
        uint8_t maxWidth = 0;
        uint8_t gapWidth = 1;
        DirectionFromX direction = DirectionFromX::RIGHT;
        symbols::Size size = symbols::Size::LARGE;
    };

    using ValueHandle = uint8_t;

    struct ValueFieldSlot
    {
        ValueFieldConfig config{};
        symbols::Rect rects[8]{};
        uint8_t rectCount = 0;
        int32_t lastIntPart = 0;
        uint16_t lastFracPart = 0;
        bool hasValue = false;
        bool active = false;
    };

    class SSD1306Handler
    {
    public:
        void init(i2c::I2CHandler *i2cHandler);
        void createMeteoScreen();
        void createLightScreen();
        void createDateTimeScreen();
        // void sendCommand(uint8_t *data, uint8_t size);
        esp_err_t sendCommand(std::initializer_list<uint8_t> bytes);
        ValueHandle createValueField(ValueFieldConfig &config);
        void updateValueField(ValueHandle handle, int32_t intPart, uint16_t fracPart);
        void updateVirtualScreen(symbols::Rect rect, uint8_t startX, uint8_t startY);
        void clearScreen();
        void sendUpdates();

    private:
        static constexpr uint8_t PAGE_COUNT = 8;
        static constexpr uint8_t COL_COUNT = 128;
        static constexpr uint8_t MAX_RANGE_COUNT = 10;
        static constexpr uint8_t RANGE_COUNT_TO_COMBINE_INTO_SINGLE = 10;

        static constexpr uint8_t NOT_SET = 0xFF;
        static constexpr uint8_t UNCHANGED_PAGE_COUNT_TO_SEPARATE = 2;
        static constexpr uint8_t UNCHANGED_COL_COUNT_TO_SEPARATE = 8;

        static constexpr uint8_t MAX_VALUE_FIELDS = 12;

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

        static constexpr int TIMEOUT = pdMS_TO_TICKS(500);
        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_;
        uint8_t screenBuf_[PAGE_COUNT][COL_COUNT] = {};
        uint8_t virtualBuf_[PAGE_COUNT][COL_COUNT] = {};
        bool dirty_[PAGE_COUNT][COL_COUNT] = {};

        uint8_t rangeDataBuf_[PAGE_COUNT * COL_COUNT];
        size_t rangeDataOffset_ = 0;

        ValueFieldSlot slots_[MAX_VALUE_FIELDS];

        SemaphoreHandle_t mutex_ = nullptr;

        void compareChanges();
        void generateRangesToUpdate(EditRange *ranges, uint8_t *count);
        void applyValueFieldToVirtualScreen(ValueFieldSlot &slot);
        void addIntPartToValueFieldSlot(ValueFieldSlot &slot, int32_t intPart);
        void addFracPartToValueFieldSlot(ValueFieldSlot &slot, int16_t fracPart);
        logger::Logger log_{"SSD1306", logger::LogLevel::ERRORS};
    };
} // sdd1306