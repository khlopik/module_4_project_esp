#include "screen.hpp"
#include "config.hpp"
#include <cstdlib>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include "symbols.hpp"
#include "helpers.hpp"
#include <cmath>
#include "freertos_mutex.hpp"
#include "logger.hpp"

// https://cdn-shop.adafruit.com/datasheets/SSD1306.pdf
namespace screen
{
    ScreenHandler::ScreenHandler(i2c::I2CHandler &bus)
        : device_{bus, lcdConfig::i2cAddress} {}

    void ScreenHandler::init()
    {
        if (!device_.init())
        {
            log_.e("Initialization has failed!");
            abort();
        }
        initialized_ = true;

        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr)
        {
            log_.e("Mutex has not been created!");
            abort();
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
    }

    esp_err_t ScreenHandler::transmitToDevice(const uint8_t *data, size_t size)
    {
        esp_err_t ret = device_.transmit(data, size);
        if (ret != ESP_OK)
        {
            ++errorCount_;
            if (errorCount_ >= MAX_ERROR_COUNT && status_ != i2c::Status::DISCONNECTED)
            {
                status_ = i2c::Status::DISCONNECTED;
                log_.e("Screen module is not responding");
            }
            return ret;
        }

        errorCount_ = 0;
        if (status_ != i2c::Status::CONNECTED)
        {
            status_ = i2c::Status::CONNECTED;
            log_.i("Screen module has been connected");
        }
        return ret;
    }

    esp_err_t ScreenHandler::sendCommand(std::initializer_list<uint8_t> bytes)
    {
        if (!initialized_)
        {
            log_.e("The sdd1306 device has not been initialized!");
            return ESP_FAIL;
        }
        if (bytes.size() < 1)
        {
            log_.e("Size must be > 0");
            return ESP_FAIL;
        }

        uint8_t cmd[bytes.size() + 1] = {
            0x00 // Command
        };
        memcpy(&cmd[1], bytes.begin(), bytes.size());
        esp_err_t ret;
        ret = transmitToDevice(cmd, sizeof(cmd));
        if (ret != ESP_OK)
        {
            log_.e("Command transmit has been failed!");
            for (size_t i = 0; i < sizeof(cmd); ++i)
            {
                log_.e("cmd[%d]: 0b" BYTE_TO_BINARY_PATTERN, i, BYTE_TO_BINARY(cmd[i]));
            }
        }
        return ret;
    }

    void ScreenHandler::updateVirtualScreen(symbols::Rect rect, int16_t startX, uint8_t startY)
    {
        log_.i("== updateVirtualScreen() ==");
        if (rect.data == nullptr || rect.width == 0 || rect.height == 0)
        {
            return;
        }

        // Обрізання по межах екрана: все, що поза масивом, просто не малюється.
        if (startX >= COL_COUNT || startX + rect.width <= 0 || startY >= PAGE_COUNT * 8)
        {
            return;
        }

        // Вертикальне обрізання.
        const uint8_t screenHeight = static_cast<uint8_t>(PAGE_COUNT * 8);
        if (static_cast<uint16_t>(startY) + rect.height > screenHeight)
        {
            rect.height = static_cast<uint8_t>(screenHeight - startY);
        }

        // Горизонтальне обрізання: зсуваємо прямокутник і звужуємо ширину.
        // srcWidth - крок (stride) у масиві даних, він залишається оригінальним.
        const uint8_t srcWidth = rect.width;
        uint16_t srcColOffset = 0;
        if (startX < 0)
        {
            srcColOffset = static_cast<uint16_t>(-startX);
            rect.width = static_cast<uint8_t>(rect.width > srcColOffset ? rect.width - srcColOffset : 0);
            startX = 0;
        }
        if (rect.width == 0)
        {
            return;
        }
        if (static_cast<uint16_t>(startX) + rect.width > COL_COUNT)
        {
            rect.width = static_cast<uint8_t>(COL_COUNT - startX);
        }

        const uint8_t startPage = startY / 8;
        const uint8_t endPage = static_cast<uint8_t>((startY + rect.height - 1) / 8);
        const uint8_t endX = static_cast<uint8_t>(startX + rect.width - 1);
        const uint8_t startPageShift = startY % 8;
        const uint8_t endPageShift = (startY + rect.height) % 8;

        // Розмір даних рахується по оригінальній ширині (крок у масиві).
        const size_t srcSize = static_cast<size_t>(srcWidth) * ((rect.height + 7) / 8);

        log_.i("startPage: %d", startPage);
        log_.i("endPage: %d", endPage);
        log_.i("endX: %d", endX);
        log_.i("startPageShift: %d", startPageShift);
        log_.i("endPageShift: %d", endPageShift);

        const int32_t startYSigned = static_cast<int32_t>(startY);
        const int32_t rectHeightSigned = static_cast<int32_t>(rect.height);

        for (size_t col = startX; col <= endX; ++col)
        {
            const size_t colOffset = (col - startX) + srcColOffset;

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
                    const size_t idx = rectBand * srcWidth + colOffset;

                    if (idx >= srcSize)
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

    void ScreenHandler::clearRegion(uint8_t startX, uint8_t startY, uint8_t width, uint8_t height)
    {
        log_.i("== clearRegion() ==");

        const uint8_t xEnd = static_cast<uint8_t>(std::min<int>(startX + width, COL_COUNT));
        const uint8_t yEnd = static_cast<uint8_t>(std::min<int>(startY + height, PAGE_COUNT * 8));

        mutex::MutexGuard lock(mutex_);
        if (!lock.isLocked())
        {
            return;
        }

        for (uint8_t y = startY; y < yEnd; ++y)
        {
            const uint8_t bitMask = static_cast<uint8_t>(1u << (y % 8));

            for (uint8_t x = startX; x < xEnd; ++x)
            {
                virtualBuf_[y / 8][x] &= static_cast<uint8_t>(~bitMask);
            }
        }
    }

    void ScreenHandler::fillRegion(uint8_t startX, uint8_t startY, uint8_t width, uint8_t height)
    {
        const uint8_t xEnd = static_cast<uint8_t>(std::min<int>(startX + width, COL_COUNT));
        const uint8_t yEnd = static_cast<uint8_t>(std::min<int>(startY + height, PAGE_COUNT * 8));

        mutex::MutexGuard lock(mutex_);
        if (!lock.isLocked())
        {
            return;
        }

        for (uint8_t y = startY; y < yEnd; ++y)
        {
            const uint8_t bitMask = static_cast<uint8_t>(1u << (y % 8));

            for (uint8_t x = startX; x < xEnd; ++x)
            {
                virtualBuf_[y / 8][x] |= bitMask;
            }
        }
    }

    void ScreenHandler::clearScreen()
    {
        log_.i("== clearScreen() ==");
        if (sendCommand({0x20, 0x00}) != ESP_OK ||
            sendCommand({0x21, 0, 127}) != ESP_OK ||
            sendCommand({
                0x22,
                0,
                7,
            }) != ESP_OK)
        {
            return;
        }
        uint8_t cmd[1025] = {0x40};
        esp_err_t ret;
        ret = transmitToDevice(cmd, sizeof(cmd));
        if (ret != ESP_OK)
        {
            log_.e("Clear screen transmit has been failed!");
        }
    }

    void ScreenHandler::compareChanges()
    {
        log_.i("== compareChanges() ==");
        isDirty_ = false;
        firstDirtyPage_ = NOT_SET;
        lastDirtyPage_ = NOT_SET;
        firstDirtyCol_ = NOT_SET;
        lastDirtyCol_ = NOT_SET;

        for (uint8_t page = 0; page < PAGE_COUNT; ++page)
        {
            for (uint8_t col = 0; col < COL_COUNT; ++col)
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
        log_.i("isDirty_: %s", isDirty_ ? "true" : "false");
        log_.i("First dirty page: %d", firstDirtyPage_);
        log_.i("Last dirty page: %d", lastDirtyPage_);
        log_.i("First dirty column: %d", firstDirtyCol_);
        log_.i("Last dirty column: %d", lastDirtyCol_);
    }

    void ScreenHandler::generateRangesToUpdate(EditRange *ranges, uint8_t *count)
    {
        log_.i("== generateRangesToUpdate() ==");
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

        for (uint8_t page = firstDirtyPage_; page <= lastDirtyPage_; ++page)
        {
            for (uint8_t col = firstDirtyCol_; col <= lastDirtyCol_; ++col)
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
        log_.i("hitCombineLimit: %s", hitCombineLimit ? "true" : "false");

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

        log_.i("Ranges to update: %d", *count);
        for (uint8_t i = 0; i < *count; ++i)
        {
            log_.i("Range %d: Page %d-%d, Column %d-%d", i, ranges[i].startPage, ranges[i].endPage, ranges[i].startCol, ranges[i].endCol);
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

    void ScreenHandler::sendUpdates()
    {
        log_.i("== sendUpdates() ==");
        uint64_t startTime = esp_timer_get_time();
        mutex::MutexGuard lock(mutex_);
        if (lock.isLocked())
        {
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
                log_.i("Sending update for range %d", i);
                uint16_t buffSize = static_cast<uint16_t>((editRanges[i].endCol - editRanges[i].startCol + 1) * (editRanges[i].endPage - editRanges[i].startPage + 1));
                if (sendCommand({0x20, 0x00}) != ESP_OK)
                {
                    return;
                }
                if (sendCommand({0x21, editRanges[i].startCol, editRanges[i].endCol}) != ESP_OK)
                {
                    return;
                }
                if (sendCommand({
                        0x22,
                        editRanges[i].startPage,
                        editRanges[i].endPage,
                    }) != ESP_OK)
                {
                    return;
                }
                uint8_t cmd[buffSize + 1] = {
                    0x40, // Graphic data
                };
                memcpy(&cmd[1], editRanges[i].data, buffSize);
                log_.i("New buffer size: %d", buffSize);
                esp_err_t ret;
                log_.i("Transmitting data...");
                ret = transmitToDevice(cmd, sizeof(cmd));
                if (ret != ESP_OK)
                {
                    log_.e("Graphic data transmit has been failed!");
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
                    log_.i("Done");
                }
            }
        } // mutex
        uint64_t endTime = esp_timer_get_time();
        log_.i("Total update time: %llu ms", (endTime - startTime) / 1000);
    }

    i2c::Status ScreenHandler::getStatus() const
    {
        return status_;
    }
}

namespace field
{
    uint8_t buildText(const char *text, symbols::Rect *out, size_t maxCount, symbols::Size size)
    {
        uint8_t count = 0;
        while (*text != '\0' && count < maxCount)
        {
            symbols::Rect glyph = symbols::getCharRect(*text++, size);
            if (glyph.width)
            {
                out[count++] = glyph;
            }
        }
        return count;
    }

    Field::Field(screen::ScreenHandler &screen, uint8_t x, uint8_t y, uint8_t width, uint8_t height, screen::DirectionFromX direction, screen::VerticalAlign valign)
        : screen_(screen), x_(x), y_(y), width_(width), height_(height), directionFromX_(direction), verticalAlign_(valign) {}

    void Field::draw(const symbols::Rect *items, size_t count) const
    {
        screen_.clearRegion(startFor(width_), y_, width_, height_);

        uint8_t x = startFor(contentWidth(items, count));
        for (size_t i = 0; i < count; ++i)
        {
            const symbols::Rect &item = items[i];
            screen_.updateVirtualScreen(item, x, alignedY(item.height));
            x += static_cast<uint8_t>(item.width + GAP);
        }
    }

    uint8_t Field::startFor(uint8_t width) const
    {
        switch (directionFromX_)
        {
        case screen::DirectionFromX::LEFT:
            return x_ - width;
        case screen::DirectionFromX::CENTER:
            return x_ - width / 2;
        default:
            return x_; // RIGHT
        }
    }

    uint8_t Field::contentWidth(const symbols::Rect *items, size_t count)
    {
        uint8_t width = 0;
        for (size_t i = 0; i < count; ++i)
        {
            width += static_cast<uint8_t>(items[i].width + (i > 0 ? GAP : 0));
        }
        return width;
    }

    uint8_t Field::alignedY(int itemHeight) const
    {
        switch (verticalAlign_)
        {
        case screen::VerticalAlign::CENTER:
            return static_cast<uint8_t>(y_ + (height_ - itemHeight) / 2);
        case screen::VerticalAlign::BOTTOM:
            return static_cast<uint8_t>(y_ + height_ - itemHeight);
        default:
            return y_;
        }
    }
}

namespace bar
{
    Bar::Bar(screen::ScreenHandler &screen, uint8_t x, uint8_t y, uint8_t width, uint8_t height,
             int32_t minValue, int32_t maxValue,
             BarDirection direction, BarScale scale)
        : screen_(screen), x_(x), y_(y), width_(width), height_(height),
          minValue_(minValue), maxValue_(maxValue), direction_(direction), scale_(scale) {}

    void Bar::drawFrame() const
    {
        screen_.fillRegion(x_, y_, width_, height_);
        screen_.clearRegion(innerX(), innerY(), innerW(), innerH());
    }

    void Bar::update(int32_t value) const
    {
        screen_.clearRegion(innerX(), innerY(), innerW(), innerH());

        const bool horizontal = (direction_ == BarDirection::LEFT || direction_ == BarDirection::RIGHT);
        const uint8_t filled = fillLength(value, horizontal ? innerW() : innerH());
        if (filled <= 0)
        {
            return;
        }

        switch (direction_)
        {
        case BarDirection::RIGHT:
            screen_.fillRegion(innerX(), innerY(), filled, innerH());
            break;
        case BarDirection::LEFT:
            screen_.fillRegion(static_cast<uint8_t>(innerX() + innerW() - filled),
                               innerY(),
                               filled,
                               innerH());
            break;
        case BarDirection::UP:
            screen_.fillRegion(innerX(),
                               static_cast<uint8_t>(innerY() + innerH() - filled),
                               innerW(),
                               filled);
            break;
        case BarDirection::DOWN:
            screen_.fillRegion(innerX(), innerY(), innerW(), filled);
            break;
        }
    }

    uint8_t Bar::innerX() const { return x_ + 1; }
    uint8_t Bar::innerY() const { return y_ + 1; }
    uint8_t Bar::innerW() const { return width_ - 2; }
    uint8_t Bar::innerH() const { return height_ - 2; }

    uint8_t Bar::fillLength(int32_t value, uint8_t inner) const
    {
        const int32_t clamped = std::min(std::max(value, minValue_), maxValue_);
        const int64_t span = static_cast<int64_t>(maxValue_) - minValue_;
        if (span <= 0)
        {
            return 0;
        }

        const int64_t offset = static_cast<int64_t>(clamped) - minValue_;

        if (scale_ == BarScale::LOGARITHMIC)
        {
            const float ratio = std::log1p(static_cast<float>(offset)) /
                                std::log1p(static_cast<float>(span));
            return static_cast<uint8_t>(ratio * inner + 0.5f);
        }
        return static_cast<uint8_t>(offset * inner / span);
    }
}