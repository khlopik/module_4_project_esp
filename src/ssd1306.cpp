#include "ssd1306.hpp"
#include "config.hpp"
#include <esp_log.h>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include "symbols.hpp"
#include "helpers.hpp"
#include <cmath>

namespace
{
    const char *TAG = "SDD1306";
} // namespace

// https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf
namespace ssd1306
{
    void SSD1306Handler::init(i2c_master_bus_handle_t masterBus)
    {
        i2c_device_config_t devConfig = {};
        devConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        devConfig.device_address = lcdConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(masterBus, &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Initialization has failed!");
            return;
        }

        sendCommand({CMD_SET_MUX_RATIO, 0x3F});
        sendCommand({CMD_DISPLAY_OFFSET, 0x00});
        sendCommand({CMD_SET_DISPLAY_START_LINE});
        sendCommand({CMD_SET_SEGMENT_REMAP});
        sendCommand({CMD_SET_COM_OUTPUT_SCAN_DIRECTION});
        sendCommand({CMD_COM_PINS_HARDWARE_CONFIG, 0x12}); // або 0x02
        sendCommand({CMD_CONTRAST_CONTROL, 0x7F});
        sendCommand({CMD_DISABLE_ENTIRE_DISPLAY_ON});
        sendCommand({CMD_SET_NORMAL_DISPLAY});
        sendCommand({CMD_SET_OSC_FREQUENCY, 0x80});
        sendCommand({CMD_ENABLE_CHARGE_PUMP_REGULATOR, 0x14});
        clearScreen();
        sendCommand({CMD_DISPLAY_ON});

        if (true)
        {
            updateVirtualScreen(symbols::temperatureIconRect, 1, 17);
            ValueFieldConfig tempValueConfig = {
                .startX = 55,
                .startY = 16,
                .showDecimals = true,
                .showSign = true,
                .decimalPlaces = 1,
                .maxWidth = 5,
                .gapWidth = 1,
                .direction = DirectionFromX::LEFT,
                .size = symbols::Size::LARGE,
            };
            ValueHandle tempValueHandle = createValueField(tempValueConfig);
            updateValueField(tempValueHandle, 25, 5);
            updateVirtualScreen(symbols::degreeRect, 60, 16);
            updateVirtualScreen(symbols::letterCRect, 65, 16);

            updateVirtualScreen(symbols::humidityIconRect, 0, 32);
            ValueFieldConfig humValueConfig = {
                .startX = 55,
                .startY = 32,
                .showDecimals = true,
                .showSign = false,
                .decimalPlaces = 1,
                .maxWidth = 0,
                .gapWidth = 1,
                .direction = DirectionFromX::LEFT,
                .size = symbols::Size::LARGE,
            };
            ValueHandle humValueHandle = createValueField(humValueConfig);
            updateValueField(humValueHandle, 63, 2);
            updateVirtualScreen(symbols::percendRect, 65, 32);

            updateVirtualScreen(symbols::pressureIconRect, 0, 48);
            ValueFieldConfig pressValueConfig = {
                .startX = 55,
                .startY = 48,
                .showDecimals = false,
                .showSign = false,
                .decimalPlaces = 0,
                .maxWidth = 0,
                .gapWidth = 1,
                .direction = DirectionFromX::LEFT,
                .size = symbols::Size::LARGE,
            };
            ValueHandle pressValueHandle = createValueField(pressValueConfig);
            updateValueField(pressValueHandle, 1013, 0);

            updateVirtualScreen(symbols::lightnessIconRect, 95, 24);
            uint8_t hLineBuff[128];
            updateVirtualScreen(symbols::getHLineRect(hLineBuff, 128, 1, 6), 0, 8);
            uint8_t vLineBuff[16];
            updateVirtualScreen(symbols::getVLineRect(vLineBuff, 1, 48), 78, 16);
            updateVirtualScreen(symbols::getVLineRect(vLineBuff, 1, 43), 120, 19);
            updateVirtualScreen(symbols::getVLineRect(vLineBuff, 1, 43), 125, 19);
            updateVirtualScreen(symbols::getVLineRect(vLineBuff, 2, 34), 122, 28);

            for (uint8_t i = 0; i < 10; ++i)
            {
                hLineBuff[i] = 0b00100000;
            }
            symbols::Rect hLineRect = {
                .width = 10,
                .height = 8,
                .data = hLineBuff,
                .mask = hLineBuff,
            };
            updateVirtualScreen(hLineRect, 118, 56);
            ValueFieldConfig lightValueConfig = {

                .startX = 82,
                .startY = 48,
                .showDecimals = false,
                .showSign = false,
                .decimalPlaces = 0,
                .maxWidth = 0,
                .gapWidth = 1,
                .direction = DirectionFromX::RIGHT,
                .size = symbols::Size::SMALL,
            };
            ValueHandle lightValueHandle = createValueField(lightValueConfig);
            updateValueField(lightValueHandle, 12345, 0);

            ValueFieldConfig dateTimeValueConfig = {
                .startX = 0,
                .startY = 2,
                .showDecimals = false,
                .showSign = false,
                .decimalPlaces = 0,
                .intDigits = 2,
                .maxWidth = 0,
                .gapWidth = 1,
                .direction = DirectionFromX::RIGHT,
                .size = symbols::Size::SMALL,
            };
            ValueHandle dateDD = createValueField(dateTimeValueConfig);
            dateTimeValueConfig.startX = 20;
            ValueHandle dateMM = createValueField(dateTimeValueConfig);
            dateTimeValueConfig.startX = 40;
            ValueHandle dateYYYY = createValueField(dateTimeValueConfig);
            updateValueField(dateDD, 2, 0);
            updateValueField(dateMM, 12, 0);
            updateValueField(dateYYYY, 26, 0);
            updateVirtualScreen(symbols::minus8Rect, 14, 2);
            updateVirtualScreen(symbols::minus8Rect, 34, 2);
        }

        if (false)
        {
            ValueFieldConfig leftConfig = {};
            leftConfig.startX = 0;
            leftConfig.startY = 32;
            leftConfig.showDecimals = true;
            leftConfig.showSign = true;
            leftConfig.decimalPlaces = 1;
            ValueFieldConfig rightConfig = {};
            rightConfig.startX = 127;
            rightConfig.startY = 32;
            rightConfig.showDecimals = true;
            rightConfig.showSign = true;
            rightConfig.decimalPlaces = 1;
            rightConfig.direction = DirectionFromX::LEFT;
            ValueHandle leftHandle = createValueField(leftConfig);
            ValueHandle rightHandle = createValueField(rightConfig);
            updateValueField(leftHandle, 25, 5);
            updateValueField(rightHandle, 25, 5);
            sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
            updateValueField(leftHandle, 24, 9);
            updateValueField(rightHandle, 24, 9);
            sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
            updateValueField(leftHandle, -7, 1);
            updateValueField(rightHandle, -7, 1);
            sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
            updateValueField(leftHandle, -15, 8);
            updateValueField(rightHandle, -15, 8);
            sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
            updateValueField(leftHandle, 1, 1);
            updateValueField(rightHandle, 1, 1);
            sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
        ESP_LOGI(TAG, "Sending updates...");
        vTaskDelay(pdMS_TO_TICKS(1000));
        sendUpdates();
    }

    void SSD1306Handler::sendCommand(uint8_t *data, uint8_t size)
    {
        if (!devHandle_)
        {
            ESP_LOGE(TAG, "The sdd1306 device has not been initialized!");
            return;
        }
        if (data == nullptr)
        {
            ESP_LOGE(TAG, "No data is provided");
            return;
        }
        if (size < 1)
        {
            ESP_LOGE(TAG, "Size must be > 0");
            return;
        }

        uint8_t cmd[size + 1] = {
            0x00 // Command
        };
        memcpy(&cmd[1], data, size);
        esp_err_t ret;
        ret = i2c_master_transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Data transmit has been failed!");
        }
    }

    void SSD1306Handler::sendCommand(std::initializer_list<uint8_t> bytes)
    {
        if (!devHandle_)
        {
            ESP_LOGE(TAG, "The sdd1306 device has not been initialized!");
            return;
        }
        if (bytes.size() < 1)
        {
            ESP_LOGE(TAG, "Size must be > 0");
            return;
        }

        uint8_t cmd[bytes.size() + 1] = {
            0x00 // Command
        };
        memcpy(&cmd[1], bytes.begin(), bytes.size());
        esp_err_t ret;
        ret = i2c_master_transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Command transmit has been failed!");
        }
    }

    void SSD1306Handler::sendData(symbols::Rect rect, uint8_t startX, uint8_t startY)
    {
        ESP_LOGI(TAG, "== sendData() ==");

        const uint8_t startPage = startY / 8;
        const uint8_t endPage = (startY + rect.height - 1) / 8;
        ESP_LOGI(TAG, "startPage: %d", startPage);
        ESP_LOGI(TAG, "endPage: %d", endPage);
        const uint8_t endX = startX + rect.width - 1;
        // const uint8_t endY = startY + rect.height - 1;

        const uint8_t startPageShift = startY % 8;
        const uint8_t endPageShift = (startY + rect.height) % 8;

        ESP_LOGI(TAG, "endX: %d", endX);
        ESP_LOGI(TAG, "startPageShift: %d", startPageShift);
        ESP_LOGI(TAG, "endPageShift: %d", endPageShift);

        uint16_t newBuffSize = rect.width * (endPage - startPage + 1);
        uint8_t newBuff[newBuffSize];
        for (size_t col = startX; col <= endX; ++col)
        {
            for (size_t page = startPage; page <= endPage; ++page)
            {
                uint8_t oldDataLowBit = (page == startPage && startPageShift != 0) ? startPageShift - 1 : helpers::NO_BIT;
                uint8_t oldDataHighBit = (page == endPage && endPageShift != 0) ? endPageShift : helpers::NO_BIT;
                uint8_t oldDataMask = helpers::maskOnes(oldDataLowBit, oldDataHighBit);
                uint8_t newDataMask = static_cast<uint8_t>(~oldDataMask);

                uint16_t newDataIndex = page == startPage ? (col - startX) : (page - startPage - (startPageShift == 0 ? 0 : 1)) * rect.width + col - startX;
                bool hasNextChunk = ((newDataIndex + rect.width) < rect.size()) && (page < endPage);
                uint16_t newDataNextChunkIndex = hasNextChunk ? newDataIndex + rect.width : 0;
                uint8_t newData;
                if (page == startPage)
                {
                    newData = (rect.data[newDataIndex] << startPageShift);
                }
                else
                {
                    newData = rect.data[newDataIndex] >> ((8 - startPageShift) % 8);
                    if (hasNextChunk)
                    {
                        uint8_t newDataNextChunk = rect.data[newDataNextChunkIndex] << (startPageShift);
                        newData = (newData) | (newDataNextChunk & helpers::maskHighOnes(startPageShift));
                    }
                }

                uint8_t oldData = screenBuf_[col][page];
                newBuff[(page - startPage) * rect.width + col - startX] = (newData & newDataMask) | (oldData & oldDataMask);
            }
        }

        sendCommand({0x20, 0x00});
        sendCommand({0x21, startX, endX});
        sendCommand({
            0x22,
            startPage,
            endPage,
        });
        uint8_t cmd[newBuffSize + 1] = {
            0x40, // Graphic data
        };
        memcpy(&cmd[1], newBuff, newBuffSize);
        ESP_LOGI(TAG, "New buffer size: %d", newBuffSize);
        esp_err_t ret;
        ESP_LOGI(TAG, "Transmitting data...");
        ret = i2c_master_transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Graphic data transmit has been failed!");
        }
        else
        {
            ESP_LOGI(TAG, "Done");
        }
    }

    ValueHandle SSD1306Handler::createValueField(ValueFieldConfig &config)
    {
        ESP_LOGI(TAG, "== createUpdatableValueRect() ==");
        for (uint8_t i = 0; i < MAX_VALUE_FIELDS; ++i)
        {
            if (!slots_[i].active)
            {
                slots_[i].config = config;
                slots_[i].active = true;
                return i;
            }
        }
        ESP_LOGE(TAG, "No available slots for value fields!");
        return NOT_SET;
    }

    void SSD1306Handler::updateValueField(ValueHandle handle, int32_t intPart, uint16_t fracPart)
    {
        ESP_LOGI(TAG, "== updateValueField() ==");
        if (handle >= MAX_VALUE_FIELDS)
        {
            ESP_LOGE(TAG, "Invalid handle: %d", handle);
            return;
        }

        ValueFieldSlot &slot = slots_[handle];
        if (!slot.active)
        {
            ESP_LOGE(TAG, "Slot %d is not active!", handle);
            return;
        }

        if (slot.lastIntPart == intPart && slot.lastFracPart == fracPart && slot.hasValue)
        {
            ESP_LOGI(TAG, "No change in value for slot %d", handle);
            return;
        }

        slot.lastIntPart = intPart;
        slot.lastFracPart = fracPart;
        slot.hasValue = true;

        applyValueFieldToVirtualScreen(slot);
    }

    void SSD1306Handler::applyValueFieldToVirtualScreen(ValueFieldSlot &slot)
    {
        ESP_LOGI(TAG, "== applyValueFieldToVirtualScreen() ==");
        if (!slot.active || !slot.hasValue)
        {
            ESP_LOGE(TAG, "Slot is not active or has no value!");
            return;
        }
        slot.rectCount = 0;

        if (slot.config.direction == DirectionFromX::RIGHT)
        {
            if (slot.config.showSign)
            {
                slot.rects[slot.rectCount++] = (slot.lastIntPart < 0) ? symbols::minusRect : symbols::plusRect;
            }

            addIntPartToValueFieldSlot(slot, slot.lastIntPart);

            if (slot.config.showDecimals)
            {
                slot.rects[slot.rectCount++] = slot.config.size == symbols::Size::SMALL ? symbols::dot8Rect : symbols::dotRect;
                addFracPartToValueFieldSlot(slot, slot.lastFracPart);
            }
        }
        else
        {
            if (slot.config.showDecimals)
            {
                addFracPartToValueFieldSlot(slot, slot.lastFracPart);
                slot.rects[slot.rectCount++] = slot.config.size == symbols::Size::SMALL ? symbols::dot8Rect : symbols::dotRect;
            }
            addIntPartToValueFieldSlot(slot, slot.lastIntPart);
            if (slot.config.showSign)
            {
                slot.rects[slot.rectCount++] = (slot.lastIntPart < 0) ? symbols::minusRect : symbols::plusRect;
            }
        }

        uint8_t gapSize = slot.config.size == symbols::Size::SMALL ? 8 : 16;
        uint8_t currentWidth = 0;
        for (uint8_t i = 0; i < slot.rectCount; ++i)
        {
            symbols::Rect &rect = slot.rects[i];
            uint8_t startX = slot.config.direction == DirectionFromX::RIGHT ? slot.config.startX + currentWidth : slot.config.startX - currentWidth - rect.width;
            updateVirtualScreen(rect, startX, slot.config.startY);
            currentWidth += rect.width;
            uint8_t gapData[8];
            uint8_t gapStartX = slot.config.direction == DirectionFromX::RIGHT ? slot.config.startX + currentWidth : slot.config.startX - currentWidth - slot.config.gapWidth;
            updateVirtualScreen(symbols::getVGapRect(gapData, slot.config.gapWidth, gapSize), gapStartX, slot.config.startY);
            currentWidth += slot.config.gapWidth;
        }
        if (currentWidth > slot.config.maxWidth)
        {
            slot.config.maxWidth = currentWidth;
        }
        else
        {
            uint8_t remainingWidth = slot.config.maxWidth - currentWidth;
            uint8_t remainingData[20];
            uint8_t remainingStartX = slot.config.direction == DirectionFromX::RIGHT ? slot.config.startX + currentWidth : slot.config.startX - currentWidth - remainingWidth;
            updateVirtualScreen(symbols::getVGapRect(remainingData, remainingWidth, gapSize), remainingStartX, slot.config.startY);
        }
    }

    void SSD1306Handler::addIntPartToValueFieldSlot(ValueFieldSlot &slot, int32_t intPart)
    {
        uint32_t currentDigit = std::abs(intPart);
        uint8_t digits[10];
        uint8_t digitCount = 0;
        do
        {
            digits[digitCount++] = currentDigit % 10;
            currentDigit /= 10;
        } while (currentDigit > 0);

        if (slot.config.direction == DirectionFromX::RIGHT)
        {
            if (slot.config.intDigits > 0 && digitCount < slot.config.intDigits)
            {
                uint8_t leadingZeros = slot.config.intDigits - digitCount;
                for (uint8_t i = 0; i < leadingZeros; ++i)
                {
                    slot.rects[slot.rectCount++] = symbols::getDigitRect(0, slot.config.size);
                }
            }
            for (int8_t i = digitCount - 1; i >= 0; --i)
            {
                slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
            }
        }
        else
        {

            for (uint8_t i = 0; i < digitCount; ++i)
            {
                slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
            }
            if (slot.config.intDigits > 0 && digitCount < slot.config.intDigits)
            {
                uint8_t leadingZeros = slot.config.intDigits - digitCount;
                for (uint8_t i = 0; i < leadingZeros; ++i)
                {
                    slot.rects[slot.rectCount++] = symbols::getDigitRect(0, slot.config.size);
                }
            }
        }
    }

    void SSD1306Handler::addFracPartToValueFieldSlot(ValueFieldSlot &slot, int16_t fracPart)
    {
        uint16_t currentDigit = fracPart;
        uint8_t digits[10];
        uint8_t digitCount = 0;
        for (uint8_t i = 0; i < slot.config.decimalPlaces; ++i)
        {
            digits[digitCount++] = currentDigit == 0 ? 0 : currentDigit % 10;
            currentDigit /= 10;
        }

        if (slot.config.direction == DirectionFromX::RIGHT)
        {
            for (int8_t i = digitCount - 1; i >= 0; --i)
            {
                slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
            }
        }
        else
        {
            for (uint8_t i = 0; i < digitCount; ++i)
            {
                slot.rects[slot.rectCount++] = symbols::getDigitRect(digits[i], slot.config.size);
            }
        }
    }

    void SSD1306Handler::updateVirtualScreen(symbols::Rect rect, uint8_t startX, uint8_t startY)
    {
        ESP_LOGI(TAG, "== updateVirtualScreen() ==");
        if (rect.data == nullptr || rect.width == 0 || rect.height == 0)
        {
            return;
        }

        const uint8_t startPage = startY / 8;
        const uint8_t endPage = (startY + rect.height - 1) / 8;
        const uint8_t endX = startX + rect.width - 1;
        const uint8_t startPageShift = startY % 8;
        const uint8_t endPageShift = (startY + rect.height) % 8;

        ESP_LOGI(TAG, "startPage: %d", startPage);
        ESP_LOGI(TAG, "endPage: %d", endPage);
        ESP_LOGI(TAG, "endX: %d", endX);
        ESP_LOGI(TAG, "startPageShift: %d", startPageShift);
        ESP_LOGI(TAG, "endPageShift: %d", endPageShift);

        const int32_t startYSigned = static_cast<int32_t>(startY);
        const int32_t rectHeightSigned = static_cast<int32_t>(rect.height);

        for (size_t col = startX; col <= endX; ++col)
        {
            const size_t colOffset = col - startX;

            for (size_t page = startPage; page <= endPage; ++page)
            {
                uint8_t newData = 0;
                uint8_t applyMask = 0;

                for (uint8_t bit = 0; bit < 8; ++bit)
                {
                    const int32_t screenY = static_cast<int32_t>(page) * 8 + static_cast<int32_t>(bit);
                    const int32_t relY = screenY - startYSigned;

                    if (relY < 0 || relY >= rectHeightSigned)
                    {
                        continue;
                    }

                    const size_t rectBand = static_cast<size_t>(relY) / 8;
                    const uint8_t rectBit = static_cast<uint8_t>(relY % 8);
                    const size_t idx = rectBand * rect.width + colOffset;

                    if (idx >= rect.size())
                    {
                        continue;
                    }

                    const uint8_t maskByte = (rect.mask != nullptr) ? rect.mask[idx] : 0xFF;
                    const bool allowChange = ((maskByte >> rectBit) & 0x01u) != 0;

                    if (allowChange)
                    {
                        const uint8_t dataBit = static_cast<uint8_t>((rect.data[idx] >> rectBit) & 0x01u);
                        const uint8_t bitPosMask = static_cast<uint8_t>(1u << bit);
                        applyMask = static_cast<uint8_t>(applyMask | bitPosMask);
                        if (dataBit != 0)
                        {
                            newData = static_cast<uint8_t>(newData | bitPosMask);
                        }
                    }
                }

                const uint8_t oldData = virtualBuf_[page][col];
                virtualBuf_[page][col] = static_cast<uint8_t>(
                    (newData & applyMask) | (oldData & static_cast<uint8_t>(~applyMask)));
            }
        }
    }

    void SSD1306Handler::clearScreen()
    {
        ESP_LOGI(TAG, "== clearScreen() ==");
        sendCommand({0x20, 0x00});
        sendCommand({0x21, 0, 127});
        sendCommand({
            0x22,
            0,
            7,
        });
        uint8_t cmd[1025] = {0x40};
        esp_err_t ret;
        ret = i2c_master_transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Graphic data transmit has been failed!");
        }
    }

    void SSD1306Handler::compareChanges()
    {
        ESP_LOGI(TAG, "== compareChanges() ==");
        isDirty_ = false;
        firstDirtyPage_ = NOT_SET;
        lastDirtyPage_ = NOT_SET;
        firstDirtyCol_ = NOT_SET;
        lastDirtyCol_ = NOT_SET;

        for (size_t page = 0; page < PAGE_COUNT; ++page)
        {
            for (size_t col = 0; col < COL_COUNT; ++col)
            {
                dirty_[page][col] = screenBuf_[page][col] != virtualBuf_[page][col];
                if (dirty_[page][col])
                {
                    isDirty_ = true;
                    if (firstDirtyPage_ == NOT_SET || page < firstDirtyPage_)
                    {
                        firstDirtyPage_ = page;
                    }
                    if (lastDirtyPage_ == NOT_SET || page > lastDirtyPage_)
                    {
                        lastDirtyPage_ = page;
                    }
                    if (firstDirtyCol_ == NOT_SET || col < firstDirtyCol_)
                    {
                        firstDirtyCol_ = col;
                    }
                    if (lastDirtyCol_ == NOT_SET || col > lastDirtyCol_)
                    {
                        lastDirtyCol_ = col;
                    }
                }
            }
        }
        ESP_LOGI(TAG, "isDirty_: %s", isDirty_ ? "true" : "false");
        ESP_LOGI(TAG, "First dirty page: %d", firstDirtyPage_);
        ESP_LOGI(TAG, "Last dirty page: %d", lastDirtyPage_);
        ESP_LOGI(TAG, "First dirty column: %d", firstDirtyCol_);
        ESP_LOGI(TAG, "Last dirty column: %d", lastDirtyCol_);
    }

    void SSD1306Handler::generateRangesToUpdate(EditRange *ranges, uint8_t *count)
    {
        ESP_LOGI(TAG, "== generateRangesToUpdate() ==");
        if (ranges == nullptr || count == nullptr)
        {
            return;
        }

        *count = 0;
        rangeDataOffset_ = 0;

        if (!isDirty_)
        {
            return;
        }

        uint8_t emptyColCounter = 0;
        bool hitCombineLimit = false;

        for (size_t page = firstDirtyPage_; page <= lastDirtyPage_; ++page)
        {
            for (size_t col = firstDirtyCol_; col <= lastDirtyCol_; ++col)
            {
                if (!dirty_[page][col])
                {
                    emptyColCounter++;
                    continue;
                }

                if (*count == 0 || emptyColCounter >= UNCHANGED_COL_COUNT_TO_SEPARATE)
                {
                    if (*count >= RANGE_COUNT_TO_COMBINE_INTO_SINGLE)
                    {
                        hitCombineLimit = true;
                        break;
                    }

                    ranges[*count].startPage = page;
                    ranges[*count].endPage = page;
                    ranges[*count].startCol = col;
                    ranges[*count].endCol = col;
                    ranges[*count].data = nullptr;
                    (*count)++;
                }
                else
                {
                    EditRange &current = ranges[*count - 1];
                    if (col < current.startCol)
                    {
                        current.startCol = col;
                    }
                    if (col > current.endCol)
                    {
                        current.endCol = col;
                    }
                    if (page > current.endPage)
                    {
                        current.endPage = page;
                    }
                }

                emptyColCounter = 0;
            }

            if (hitCombineLimit)
            {
                break;
            }
        }
        ESP_LOGI(TAG, "hitCombineLimit: %s", hitCombineLimit ? "true" : "false");

        if (hitCombineLimit)
        {
            const size_t rowBytes = lastDirtyCol_ - firstDirtyCol_ + 1;
            const size_t startOffset = rangeDataOffset_;
            size_t offset = startOffset;

            for (size_t page = firstDirtyPage_; page <= lastDirtyPage_; ++page)
            {
                memcpy(&rangeDataBuf_[offset], &virtualBuf_[page][firstDirtyCol_], rowBytes);
                offset += rowBytes;
            }

            ranges[0].startPage = firstDirtyPage_;
            ranges[0].endPage = lastDirtyPage_;
            ranges[0].startCol = firstDirtyCol_;
            ranges[0].endCol = lastDirtyCol_;
            ranges[0].data = &rangeDataBuf_[startOffset];
            rangeDataOffset_ = offset;
            *count = 1;
            return;
        }

        ESP_LOGI(TAG, "Ranges to update: %d", *count);
        for (uint8_t i = 0; i < *count; ++i)
        {
            ESP_LOGI(TAG, "Range %d: Page %d-%d, Column %d-%d", i, ranges[i].startPage, ranges[i].endPage, ranges[i].startCol, ranges[i].endCol);
            const size_t rowBytes = ranges[i].endCol - ranges[i].startCol + 1;
            const size_t startOffset = rangeDataOffset_;
            size_t offset = startOffset;

            for (size_t page = ranges[i].startPage; page <= ranges[i].endPage; ++page)
            {
                memcpy(&rangeDataBuf_[offset], &virtualBuf_[page][ranges[i].startCol], rowBytes);
                offset += rowBytes;
            }

            ranges[i].data = &rangeDataBuf_[startOffset];
            rangeDataOffset_ = offset;
        }
    }

    void SSD1306Handler::sendUpdates()
    {
        ESP_LOGI(TAG, "== sendUpdates() ==");
        uint64_t startTime = esp_timer_get_time();
        compareChanges();
        if (!isDirty_)
        {
            return;
        }

        EditRange editRanges[MAX_RANGE_COUNT];
        uint8_t rangeCount = 0;
        generateRangesToUpdate(editRanges, &rangeCount);
        for (uint8_t i = 0; i < rangeCount; ++i)
        {
            ESP_LOGI(TAG, "Sending update for range %d", i);
            uint16_t buffSize = (editRanges[i].endCol - editRanges[i].startCol + 1) * (editRanges[i].endPage - editRanges[i].startPage + 1);
            sendCommand({0x20, 0x00});
            sendCommand({0x21, editRanges[i].startCol, editRanges[i].endCol});
            sendCommand({
                0x22,
                editRanges[i].startPage,
                editRanges[i].endPage,
            });
            uint8_t cmd[buffSize + 1] = {
                0x40, // Graphic data
            };
            memcpy(&cmd[1], editRanges[i].data, buffSize);
            ESP_LOGI(TAG, "New buffer size: %d", buffSize);
            esp_err_t ret;
            ESP_LOGI(TAG, "Transmitting data...");
            ret = i2c_master_transmit(devHandle_, cmd, sizeof(cmd), TIMEOUT);
            if (ret != ESP_OK)
            {
                ESP_LOGE(TAG, "Graphic data transmit has been failed!");
            }
            else
            {
                for (uint8_t page = editRanges[i].startPage; page <= editRanges[i].endPage; ++page)
                {
                    for (uint8_t col = editRanges[i].startCol; col <= editRanges[i].endCol; ++col)
                    {
                        screenBuf_[page][col] = virtualBuf_[page][col];
                    }
                }
                ESP_LOGI(TAG, "Done");
            }
        }
        uint64_t endTime = esp_timer_get_time();
        ESP_LOGI(TAG, "Total update time: %llu ms", (endTime - startTime) / 1000);
    }
}