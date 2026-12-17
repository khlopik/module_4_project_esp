#include "config.hpp"
#include "driver/uart.h"
#include "button.hpp"
#include "led.hpp"
#include "uart.hpp"
#include "config.hpp"
#include "i2c.hpp"
#include "screen.hpp"
#include "dashboard.hpp"
#include "meteo.hpp"
#include "light.hpp"
#include "rtc.hpp"
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include <time.h>
#include <sys/time.h>
#include <cstdlib>
#include "console.hpp"
#include "commands.hpp"
#include "logger.hpp"

namespace
{
    inline logger::Logger log_{"MAIN", logger::LogLevel::ERRORS};

    button::ButtonHandler buttonHandler;
    led::LedHandler ledHandle;
    uart::UartHandler uartHandler;
    // I2C
    i2c::I2CHandler i2cHandler;
    meteo::MeteoHandler meteoHandler{i2cHandler};
    light::LightHandler lightHandler{i2cHandler};
    rtc::RTCHandler rtcHandler{i2cHandler};
    screen::ScreenHandler screenHandler{i2cHandler};

    dashboard::SectionHandles dashboardSections{screenHandler};
    console::ConsoleHandler consoleHandler;

    // Час останньої команди RGB від STM. Після RGB_IDLE_TIMEOUT_MS без
    // нових команд показуємо секцію meteo замість RGB-сегмента.
    constexpr uint32_t RGB_IDLE_TIMEOUT_MS = 1000;
    // uint64_t lastRgbCommandTime = 0;

    void onSTMCommand(uart::RxCommand cmd)
    {
        log_.i("== onSTMCommand ==");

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
            break;
        case uart::CommandType::G:
            ledHandle.setColor(led::Color::Green, cmd.value);
            break;
        case uart::CommandType::B:
            ledHandle.setColor(led::Color::Blue, cmd.value);
            break;
        default:
            break;
        }

        // RGB-сегмент показуємо лише коли LED увімкнений: якщо LED вимкнено,
        // на екрані лишається звичайна секція meteo.
        // if (ledHandle.isOn())
        // {
        //     lastRgbCommandTime = esp_timer_get_time() / 1000;
        //     dashboard::showRgbSection(screenHandler, dashboardHandles,
        //                               ledHandle.getRed(), ledHandle.getGreen(), ledHandle.getBlue());
        // }
        // else if (dashboard::isRgbSectionVisible())
        // {
        //     // LED вимкнули - одразу повертаємо секцію meteo.
        //     dashboard::showMeteoSection(screenHandler, dashboardHandles);
        // }
        // screenHandler.sendUpdates();
    }

    void onButtonPress(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonPress);
    }

    void OnButtonRelease(void *arg, void *data)
    {
        uartHandler.sendCommandToQueue(uart::TxCommand::ButtonRelease);
    }

    void updateMeteo(void *pvParams)
    {
        while (true)
        {
            const bool meteoConnected = meteoHandler.getStatus() == i2c::Status::CONNECTED;

            if (meteoConnected)
            {
                dashboard::MeteoData data = {
                    .temperature = meteoHandler.getTempScaled(),
                    .humidity = meteoHandler.getHumScaled(),
                    .pressure = meteoHandler.getPresScaled(),
                };
                dashboardSections.meteoSection.update(data);
            }
            else
            {
                dashboardSections.meteoSection.renderNoSensor();
            }

            screenHandler.sendUpdates();

            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    void updateDateTime(void *pvParams)
    {
        while (true)
        {
            // Читаємо час з RTC: цим же оновлюється стан підключення модуля.
            rtcHandler.update();
            const bool rtcConnected = rtcHandler.getStatus() == i2c::Status::CONNECTED;

            // Системний час синхронізується з RTC лише один раз - коли модуль
            // з'явився, а час ще не було встановлено (вручну або з RTC).

            if (rtcConnected && !rtcHandler.isSystemTimeSet())
            {
                rtcHandler.syncSystemTime();
            }

            time_t currentTime;
            time(&currentTime);
            tm timeInfo = {};
            localtime_r(&currentTime, &timeInfo);

            if (rtcConnected)
            {
                dashboardSections.dateTimeSection.updateDate(timeInfo);
            }
            else
            {
                dashboardSections.dateTimeSection.renderNoSensor();
            }
            dashboardSections.dateTimeSection.updateTime(timeInfo);
            screenHandler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    // Слідкує за бездіяльністю RGB-керування: через 1 секунду після останньої
    // команди повертаємо на екрані секцію meteo.
    // void updateRgbSectionTimeoutTask(void *pvParams)
    // {
    //     while (true)
    //     {
    //         const uint64_t now = esp_timer_get_time() / 1000;
    //         // if (dashboard::isRgbSectionVisible() && (now - lastRgbCommandTime) >= RGB_IDLE_TIMEOUT_MS)
    //         // {
    //         //     log_.i("RGB idle timeout, returning to meteo section");
    //         //     dashboard::showMeteoSection(screenHandler, dashboardHandles);
    //         //     screenHandler.sendUpdates();
    //         // }
    //         vTaskDelay(pdMS_TO_TICKS(100));
    //     }
    // }

    void updateLightValueOnScreenTask(void *pvParams)
    {
        log_.i("== updateLightValueOnScreenTask ==");
        while (true)
        {
            const bool lightConnected = lightHandler.getStatus() == i2c::Status::CONNECTED;

            if (lightConnected)
            {
                dashboardSections.lightSection.update(lightHandler.getValue());
            }
            else
            {
                dashboardSections.lightSection.renderNoSensor();
            }

            screenHandler.sendUpdates();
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
    log_.i_always("== SETUP() ==");
    uartHandler.setCallback(&onSTMCommand);

    screenHandler.init();
    // dashboardHandles = dashboard::init(screenHandler);
    dashboardSections.init();
    screenHandler.sendUpdates();

    meteoHandler.init();
    lightHandler.init();
    rtcHandler.init();
    commands::init({&meteoHandler, &lightHandler, &rtcHandler, &screenHandler, &consoleHandler});

    // i2cHandler.scan();

    consoleHandler.init();
    consoleHandler.setCallbackOnCommand(&commands::onUserCommand);
    consoleHandler.setCallbackOnInput(&commands::onUserInput);

    rtcHandler.update();

    if (xTaskCreate(&updateMeteo, "UpdateMeteo", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateDateTime, "UpdateTime", 4096, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateLightValueOnScreenTask, "UpdateLightValue", 3072, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    // if (xTaskCreate(&updateRgbSectionTimeoutTask, "RgbTimeout", 2048, NULL, 2, NULL) != pdPASS)
    // {
    //     abort();
    // }
}

void app()
{
}

extern "C" void app_main()
{
    setup();
}