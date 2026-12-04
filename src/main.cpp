#include "config.hpp"
#include "driver/uart.h"
#include "button.hpp"
#include "led.hpp"
#include "uart.hpp"
#include "esp_log.h"
#include "config.hpp"
#include "i2c.hpp"
#include "lcd.hpp"
#include "ssd1306.hpp"
#include "meteo.hpp"
#include "bh1750.hpp"
#include "rtc.hpp"
#include "freertos/FreeRTOS.h"
#include <time.h>
#include <sys/time.h>
#include "console.hpp"

namespace
{
    const char *TAG = "MAIN";
    const bool enableDebugLogs = false;

#define debugLog(fmt, ...)                     \
    do                                         \
    {                                          \
        if (enableDebugLogs)                   \
        {                                      \
            ESP_LOGI(TAG, fmt, ##__VA_ARGS__); \
        }                                      \
    } while (0)

    button::ButtonHandler buttonHandler;
    led::LedHandler ledHandle;
    lcd::LcdHandler lcdHandle;
    uart::UartHandler uartHandler;
    meteo::MeteoConfig meteoHandlerConfig = {
        .tempDecimalPlaces = 1,
        .humidDecimalPlaces = 1,
        .pressureDecimalPlaces = 0,
    };
    meteo::MeteoHandler meteoHandler;
    bh1750::BH1750Handler bh1750Handler;
    i2c::I2CHandler i2cHandler;
    rtc::RTCHandler rtcHandler;
    ssd1306::SSD1306Handler ssd1306Handler;

    struct ScreenValueHandles
    {
        ssd1306::ValueHandle temp;
        ssd1306::ValueHandle humid;
        ssd1306::ValueHandle pres;
        ssd1306::ValueHandle light;
        ssd1306::ValueHandle day;
        ssd1306::ValueHandle month;
        ssd1306::ValueHandle year;
        ssd1306::ValueHandle hours;
        ssd1306::ValueHandle minutes;
        ssd1306::ValueHandle seconds;
    };
    ScreenValueHandles screenHandles;
    console::ConsoleHandler consoleHandler;

    uint8_t convertRGBValueToBarHeight(uint8_t value)
    {
        return value * lcdConfig::maxBarHeight / ledConfig::maxColorValue;
    }

    void onSTMCommand(uart::RxCommand cmd)
    {
        debugLog("== onSTMCommand ==");
        lcd::Color colorToUpdate = lcd::Color::Unknown;

        switch (cmd.type)
        {
        case uart::CommandType::OFF:
            ledHandle.turnOff();
            break;
        case uart::CommandType::ON:
            ledHandle.turnOn();
            break;
        case uart::CommandType::R:
            ledHandle.setColor(led::Color::Red, cmd.value);
            colorToUpdate = lcd::Color::Red;
            break;
        case uart::CommandType::G:
            ledHandle.setColor(led::Color::Green, cmd.value);
            colorToUpdate = lcd::Color::Green;
            break;
        case uart::CommandType::B:
            ledHandle.setColor(led::Color::Blue, cmd.value);
            colorToUpdate = lcd::Color::Blue;
            break;
        default:
            break;
        }

        if (colorToUpdate != lcd::Color::Unknown)
        {
            lcdHandle.updateBarData(colorToUpdate, convertRGBValueToBarHeight(cmd.value), cmd.value);
        }
    }

    void onButtonPress(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonPress);
    }

    void OnButtonRelease(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonRelease);
    }

    void onTemperatureUpdate(uint16_t intPart, uint16_t fracPart)
    {
        debugLog("Temperature update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(screenHandles.temp, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void onHumidityUpdate(uint16_t intPart, uint16_t fracPart)
    {
        debugLog("Humidity update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(screenHandles.humid, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void onPressureUpdate(uint16_t intPart, uint16_t fracPart)
    {
        debugLog("Pressure update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(screenHandles.pres, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void updateMeteo(void *pvParams)
    {
        constexpr int32_t NOT_SET = 0xFFFF;
        int32_t lastTemp = NOT_SET;
        uint32_t lastHum = NOT_SET;
        uint32_t lastPres = NOT_SET;

        while (true)
        {
            int32_t temp = meteoHandler.getTempScaled();
            if (temp != lastTemp)
            {
                lastTemp = temp;
                int32_t intPart = temp / 10;
                uint16_t fracPart = temp % 10;
                ESP_LOGI(TAG, "temp int part: %d", intPart);
                ESP_LOGI(TAG, "temp frac part: %d", fracPart);
                ssd1306Handler.updateValueField(screenHandles.temp, intPart, fracPart);
            }

            uint32_t hum = meteoHandler.getHumScaled();
            if (hum != lastHum)
            {
                lastHum = hum;
                int32_t intPart = hum / 10;
                uint16_t fracPart = hum % 10;
                ESP_LOGI(TAG, "hum int part: %d", intPart);
                ESP_LOGI(TAG, "hum frac part: %d", fracPart);
                ssd1306Handler.updateValueField(screenHandles.humid, intPart, fracPart);
            }

            uint32_t pres = meteoHandler.getPresScaled();
            if (pres != lastPres)
            {
                lastPres = pres;
                ESP_LOGI(TAG, "pres int part: %d", pres);
                ssd1306Handler.updateValueField(screenHandles.pres, pres, 0);
            }
            ssd1306Handler.sendUpdates();

            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    void updateDateTime(void *pvParams)
    {
        struct CurrentValue
        {
            uint8_t day = 0;
            uint8_t month = 0;
            uint8_t year = 0;
            uint8_t hours = 0;
            uint8_t minutes = 0;
            uint8_t seconds = 0;
        };
        CurrentValue currentValue;
        bool isFirstRun = false;
        while (true)
        {
            time_t currentTime;
            time(&currentTime);
            tm timeInfo = {};
            localtime_r(&currentTime, &timeInfo);

            if (timeInfo.tm_mday != currentValue.day || isFirstRun)
            {
                currentValue.day = static_cast<uint8_t>(timeInfo.tm_mday);
                ssd1306Handler.updateValueField(screenHandles.day, currentValue.day, 0);
            }

            if (timeInfo.tm_mon + 1 != currentValue.month || isFirstRun)
            {
                currentValue.month = static_cast<uint8_t>(timeInfo.tm_mon + 1);
                ssd1306Handler.updateValueField(screenHandles.month, currentValue.month, 0);
            }

            if (timeInfo.tm_year - 100 != currentValue.year || isFirstRun)
            {
                currentValue.year = static_cast<uint8_t>(timeInfo.tm_year - 100);
                ssd1306Handler.updateValueField(screenHandles.year, currentValue.year, 0);
            }

            if (timeInfo.tm_hour != currentValue.hours || isFirstRun)
            {
                currentValue.hours = static_cast<uint8_t>(timeInfo.tm_hour);
                ssd1306Handler.updateValueField(screenHandles.hours, currentValue.hours, 0);
            }

            if (timeInfo.tm_min != currentValue.minutes || isFirstRun)
            {
                currentValue.minutes = static_cast<uint8_t>(timeInfo.tm_min);
                ssd1306Handler.updateValueField(screenHandles.minutes, currentValue.minutes, 0);
            }

            if (timeInfo.tm_sec != currentValue.seconds || isFirstRun)
            {
                currentValue.seconds = static_cast<uint8_t>(timeInfo.tm_sec);
                ssd1306Handler.updateValueField(screenHandles.seconds, currentValue.seconds, 0);
            }
            // char date[11];
            // strftime(date, sizeof(date), "%Y-%m-%d", &timeInfo);
            // char time[11];
            // strftime(time, sizeof(time), "%H-%M-%S", &timeInfo);
            // snprintf(date, sizeof(date), "%d-%d-%d", timeInfo.tm_year, timeInfo.tm_mon + 1, timeInfo.tm_mday);
            // debugLog(TAG, "Date/Time: %s, %s", date, time);
            // lcdHandle.updateDateTimeItem(date, time);
            isFirstRun = true;
            ssd1306Handler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    void initScreenValues()
    {
        ssd1306::ValueFieldConfig valueConfig = {
            .startX = 55,
            .startY = 16,
            .showDecimals = true,
            .showSign = true,
            .decimalPlaces = meteoConfig::tempDecimalPlaces,
            .maxWidth = 5,
            .gapWidth = 1,
            .direction = ssd1306::DirectionFromX::LEFT,
            .size = symbols::Size::LARGE,
        };
        screenHandles.temp = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startY = 32;
        valueConfig.showSign = false;
        screenHandles.humid = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startY = 48;
        valueConfig.showDecimals = false;
        screenHandles.pres = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startX = 82;
        valueConfig.direction = ssd1306::DirectionFromX::RIGHT;
        valueConfig.size = symbols::Size::SMALL;
        screenHandles.light = ssd1306Handler.createValueField(valueConfig);

        ssd1306::ValueFieldConfig dateTimeValueConfig = {
            .startX = 0,
            .startY = 2,
            .showDecimals = false,
            .showSign = false,
            .decimalPlaces = 0,
            .intDigits = 2,
            .maxWidth = 0,
            .gapWidth = 1,
            .direction = ssd1306::DirectionFromX::RIGHT,
            .size = symbols::Size::SMALL,
        };
        screenHandles.day = ssd1306Handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 20;
        screenHandles.month = ssd1306Handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 40;
        screenHandles.year = ssd1306Handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 75;
        screenHandles.hours = ssd1306Handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 95;
        screenHandles.minutes = ssd1306Handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 115;
        screenHandles.seconds = ssd1306Handler.createValueField(dateTimeValueConfig);
    }

    void updateLightValueOnScreenTask(void *pvParams)
    {
        uint32_t lastLightValue = 0;
        while (true)
        {

            uint32_t lightValue = bh1750Handler.getValue();
            if (lightValue != lastLightValue)
            {
                debugLog("Light value update: %u", lightValue);
                ssd1306Handler.updateValueField(screenHandles.light, lightValue, 0);
                ssd1306Handler.sendUpdates();

                lastLightValue = lightValue;
            }
            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    void onUserCommand(console::Command cmd)
    {
        switch (cmd)
        {
        case console::Command::HELP:
            ESP_LOGI(TAG, "Here is some help!");
            break;
        case console::Command::SET_DATETIME:
            ESP_LOGI(TAG, "Enter new date and time in the following format: YYYY-MM-DD HH:mm:ss");
            consoleHandler.setInputMode(console::InputMode::INPUT);
            break;
        default:
            break;
        }
    }
    void onUserInput(const char *line)
    {
        ESP_LOGI(TAG, "User line is %s", line);
        int y, mo, d, h, mi, s;
        if (sscanf(line, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &s) == 6 &&
            mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h < 24 && mi < 60 && s < 60 && y >= 2000 && y <= 2099)
        {
            rtcHandler.resetAndRun();
            uint8_t timeData[8] = {
                0x00,
                helpers::valueToBcd(s),
                helpers::valueToBcd(mi),
                helpers::valueToBcd(h),
                helpers::valueToBcd(1),
                helpers::valueToBcd(h),
                helpers::valueToBcd(mo),
                helpers::valueToBcd(y - 2000),
            };
            rtcHandler.setTime(timeData);
            rtcHandler.update();
        }
        else
        {
            ESP_LOGE(TAG, "Invalid format for the date/time: YYYY-MM-DD HH:mm:ss");
        }
    }
} // namespace

void setup()
{
    ledHandle.init();
    i2cHandler.init();
    buttonHandler.init(buttonConfig::pin, buttonConfig::shortPressTimeMs, buttonConfig::activeLevel);
    buttonHandler.setOnPressCallback(&onButtonPress);
    buttonHandler.setOnReleaseCallback(&OnButtonRelease);
    uartHandler.init(uartConfig::rxPin, uartConfig::txPin);
    vTaskDelay(pdMS_TO_TICKS(3000));
    debugLog("== SETUP() ==");
    uartHandler.setCallback(&onSTMCommand);
    i2cHandler.scan();

    ssd1306Handler.init(&i2cHandler);
    ssd1306Handler.createMeteoScreen();
    ssd1306Handler.createLightScreen();
    ssd1306Handler.createDateTimeScreen();
    ssd1306Handler.sendUpdates();
    initScreenValues();

    meteoHandler.init(&i2cHandler, meteoHandlerConfig);
    meteoHandler.setCallbackOnTemperatureUpdate(&onTemperatureUpdate);
    meteoHandler.setCallbackOnHumidityUpdate(&onHumidityUpdate);
    meteoHandler.setCallbackOnPressureUpdate(&onPressureUpdate);

    bh1750Handler.init(i2cHandler.getMasterBus());
    rtcHandler.init(&i2cHandler);

    consoleHandler.init();
    consoleHandler.setCallbackOnCommand(&onUserCommand);
    consoleHandler.setCallbackOnInput(&onUserInput);

    // vTaskDelay(pdMS_TO_TICKS(3000));
    rtcHandler.update();

    if (xTaskCreate(&updateMeteo, "UpdateMeteo", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }

    if (xTaskCreate(&updateDateTime, "UpdateTime", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateLightValueOnScreenTask, "UpdateLightValue", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
}

void app()
{
}

extern "C" void app_main()
{
    setup();
}