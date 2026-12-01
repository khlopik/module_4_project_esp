#include "ssd1306.hpp"
#include "config.hpp"
#include <esp_log.h>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include "symbols.hpp"

namespace
{
    const char *TAG = "SDD1306";
    constexpr uint8_t NO_BIT = 0xFFu;

    // Ones to the N's bit
    uint8_t maskLowOnes(uint8_t n)
    {
        return static_cast<uint8_t>((1u << (n + 1)) - 1u);
    }

    // Zeros to the N's bit
    uint8_t maskLowZeros(uint8_t n)
    {
        return static_cast<uint8_t>(~maskLowOnes(n));
    }

    // Ones from the N's bit
    uint8_t maskHighOnes(uint8_t n)
    {
        return static_cast<uint8_t>(~((1u << n) - 1u));
    }

    // Zeros from the N's bit
    uint8_t maskHighZeros(uint8_t n)
    {
        return static_cast<uint8_t>(~maskHighOnes(n));
    }

    // Ones to the N's bit and from the M's bit
    uint8_t maskOnes(uint8_t lowBit, uint8_t highBit)
    {
        uint8_t low = (lowBit < 8u) ? maskLowOnes(lowBit) : 0u;
        uint8_t high = (highBit < 8u) ? maskHighOnes(highBit) : 0u;
        return static_cast<uint8_t>(low | high);
    }

    // Zeros to the N's bit and from the M's bit
    uint8_t maskZeros(uint8_t lowBit, uint8_t highBit)
    {
        return static_cast<uint8_t>(~maskOnes(lowBit, highBit));
    }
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

        updateVirtualScreen(symbols::temperatureIconRect, 1, 17);
        updateVirtualScreen(symbols::getDigitRect(2), 29, 16);
        updateVirtualScreen(symbols::getDigitRect(5), 38, 16);
        updateVirtualScreen(symbols::plusRect, 20, 16);
        updateVirtualScreen(symbols::dotRect, 47, 16);
        updateVirtualScreen(symbols::getDigitRect(3), 52, 16);
        updateVirtualScreen(symbols::degreeRect, 65, 16);
        updateVirtualScreen(symbols::letterCRect, 70, 16);
        updateVirtualScreen(symbols::humidityIconRect, 0, 32);
        updateVirtualScreen(symbols::getDigitRect(4), 29, 32);
        updateVirtualScreen(symbols::getDigitRect(9), 38, 32);
        updateVirtualScreen(symbols::dotRect, 47, 32);
        updateVirtualScreen(symbols::getDigitRect(7), 52, 32);
        updateVirtualScreen(symbols::percendRect, 70, 32);
        updateVirtualScreen(symbols::pressureIconRect, 0, 48);
        updateVirtualScreen(symbols::getDigitRect(7), 29, 48);
        updateVirtualScreen(symbols::getDigitRect(6), 38, 48);
        updateVirtualScreen(symbols::getDigitRect(8), 47, 48);

        vTaskDelay(pdMS_TO_TICKS(1000));
        ESP_LOGI(TAG, "Sending updates...");
        vTaskDelay(pdMS_TO_TICKS(1000));
        sendUpdates();

        compareChanges();
        ESP_LOGI(TAG, "RepeatingSending updates...");
        vTaskDelay(pdMS_TO_TICKS(1000));
        sendUpdates();

        // Rect frameRect = {
        //     .width = 18,
        //     .height = 8,
        //     .data = frame[0],
        // };

        // uint8_t counter = 0;
        // while (true)
        // {
        //     frameRect.data = frame[counter];
        //     sendData(frameRect, 18, 20, 24);
        //     counter = (counter + 1) % 6;
        //     vTaskDelay(pdMS_TO_TICKS(20));
        // }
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
                uint8_t oldDataLowBit = (page == startPage && startPageShift != 0) ? startPageShift - 1 : NO_BIT;
                uint8_t oldDataHighBit = (page == endPage && endPageShift != 0) ? endPageShift : NO_BIT;
                uint8_t oldDataMask = maskOnes(oldDataLowBit, oldDataHighBit);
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
                        newData = (newData) | (newDataNextChunk & maskHighOnes(startPageShift));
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

    void SSD1306Handler::updateVirtualScreen(symbols::Rect rect, uint8_t startX, uint8_t startY)
    {
        ESP_LOGI(TAG, "== updateVirtualScreen() ==");
        const uint8_t startPage = startY / 8;
        const uint8_t endPage = (startY + rect.height - 1) / 8;
        ESP_LOGI(TAG, "startPage: %d", startPage);
        ESP_LOGI(TAG, "endPage: %d", endPage);

        const uint8_t endX = startX + rect.width - 1;
        const uint8_t startPageShift = startY % 8;
        const uint8_t endPageShift = (startY + rect.height) % 8;

        ESP_LOGI(TAG, "endX: %d", endX);
        ESP_LOGI(TAG, "startPageShift: %d", startPageShift);
        ESP_LOGI(TAG, "endPageShift: %d", endPageShift);

        for (size_t col = startX; col <= endX; ++col)
        {
            for (size_t page = startPage; page <= endPage; ++page)
            {
                uint8_t oldDataLowBit = (page == startPage && startPageShift != 0) ? startPageShift - 1 : NO_BIT;
                uint8_t oldDataHighBit = (page == endPage && endPageShift != 0) ? endPageShift : NO_BIT;
                uint8_t oldDataMask = maskOnes(oldDataLowBit, oldDataHighBit);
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
                        newData = (newData) | (newDataNextChunk & maskHighOnes(startPageShift));
                    }
                }

                uint8_t oldData = screenBuf_[col][page];
                virtualBuf_[page][col] = (newData & newDataMask) | (oldData & oldDataMask);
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