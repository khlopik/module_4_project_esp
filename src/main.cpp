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

namespace
{
    const char *TAG = "MAIN";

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
    ssd1306::ValueHandle tempValueOnScreenHandle;
    ssd1306::ValueHandle humidValueOnScreenHandle;
    ssd1306::ValueHandle presValueOnScreenHandle;
    ssd1306::ValueHandle lightValueOnScreenHandle;

    uint8_t convertRGBValueToBarHeight(uint8_t value)
    {
        return value * lcdConfig::maxBarHeight / ledConfig::maxColorValue;
    }

    void onSTMCommand(uart::RxCommand cmd)
    {
        ESP_LOGI(TAG, "onSTMCommand");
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
        ESP_LOGI(TAG, "Temperature update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(tempValueOnScreenHandle, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void onHumidityUpdate(uint16_t intPart, uint16_t fracPart)
    {
        ESP_LOGI(TAG, "Humidity update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(humidValueOnScreenHandle, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void onPressureUpdate(uint16_t intPart, uint16_t fracPart)
    {
        ESP_LOGI(TAG, "Pressure update: %d.%d", intPart, fracPart);
        ssd1306Handler.updateValueField(presValueOnScreenHandle, intPart, fracPart);
        ssd1306Handler.sendUpdates();
    }

    void updateDateTime(void *pvParams)
    {
        while (true)
        {
            time_t currentTime;
            time(&currentTime);
            tm timeInfo = {};
            localtime_r(&currentTime, &timeInfo);
            char date[11];
            strftime(date, sizeof(date), "%Y-%m-%d", &timeInfo);
            char time[11];
            strftime(time, sizeof(time), "%H-%M-%S", &timeInfo);
            // snprintf(date, sizeof(date), "%d-%d-%d", timeInfo.tm_year, timeInfo.tm_mon + 1, timeInfo.tm_mday);
            // ESP_LOGI(TAG, "Date/Time: %s, %s", date, time);
            // lcdHandle.updateDateTimeItem(date, time);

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
        tempValueOnScreenHandle = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startY = 32;
        valueConfig.showSign = false;
        humidValueOnScreenHandle = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startY = 48;
        valueConfig.showDecimals = false;
        presValueOnScreenHandle = ssd1306Handler.createValueField(valueConfig);

        valueConfig.startX = 82;
        valueConfig.direction = ssd1306::DirectionFromX::RIGHT;
        valueConfig.size = symbols::Size::SMALL;
        lightValueOnScreenHandle = ssd1306Handler.createValueField(valueConfig);
    }

    void updateLightValueOnScreenTask(void *pvParams)
    {
        uint32_t lastLightValue = 0;
        while (true)
        {

            uint32_t lightValue = bh1750Handler.getValue();
            if (lightValue != lastLightValue)
            {
                ESP_LOGI(TAG, "Light value update: %u", lightValue);
                ssd1306Handler.updateValueField(lightValueOnScreenHandle, lightValue, 0);
                ssd1306Handler.sendUpdates();

                lastLightValue = lightValue;
            }
            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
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
    ESP_LOGI(TAG, "== SETUP() ==");
    uartHandler.setCallback(&onSTMCommand);
    i2cHandler.scan();
    // lcdHandle.init(i2cHandler.getMasterBus());
    ssd1306Handler.init(i2cHandler.getMasterBus());
    ssd1306Handler.createMeteoScreen();
    ssd1306Handler.createLightScreen();
    ssd1306Handler.createDateTimeScreen();
    ssd1306Handler.sendUpdates();
    initScreenValues();
    meteoHandler.init(meteoHandlerConfig);
    meteoHandler.setCallbackOnTemperatureUpdate(&onTemperatureUpdate);
    meteoHandler.setCallbackOnHumidityUpdate(&onHumidityUpdate);
    meteoHandler.setCallbackOnPressureUpdate(&onPressureUpdate);
    bh1750Handler.init(i2cHandler.getMasterBus());
    rtcHandler.init(i2cHandler.getMasterBus());

    // rtcHandler.resetAndRun();
    // uint8_t timeData[8] = {
    //     0x00,
    //     rtc::valueToBcd(0),
    //     rtc::valueToBcd(45),
    //     rtc::valueToBcd(15),
    //     rtc::valueToBcd(1),
    //     rtc::valueToBcd(23),
    //     rtc::valueToBcd(11),
    //     rtc::valueToBcd(26),
    // };
    // // rtcHandler.setTime(timeData);
    // vTaskDelay(pdMS_TO_TICKS(3000));
    rtcHandler.update();
    // // rtcHandler.updateSeconds();
    // vTaskDelay(pdMS_TO_TICKS(3000));
    // rtcHandler.printTime();
    // vTaskDelay(pdMS_TO_TICKS(3000));
    // rtcHandler.printTime();
    // vTaskDelay(pdMS_TO_TICKS(3000));
    // rtcHandler.printTime();
    // rtcHandler.updateSeconds();
    // vTaskDelay(pdMS_TO_TICKS(3000));
    // rtcHandler.updateSeconds();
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