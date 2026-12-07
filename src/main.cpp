#include "config.hpp"
#include "driver/uart.h"
#include "button.hpp"
#include "led.hpp"
#include "uart.hpp"
#include "esp_log.h"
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
#include "console.hpp"
#include "logger.hpp"

namespace
{
    inline logger::Logger log_{"MAIN", logger::LogLevel::ERRORS};

    button::ButtonHandler buttonHandler;
    led::LedHandler ledHandle;
    uart::UartHandler uartHandler;
    meteo::MeteoConfig meteoHandlerConfig = {
        .tempDecimalPlaces = 1,
        .humidDecimalPlaces = 1,
        .pressureDecimalPlaces = 0,
    };
    meteo::MeteoHandler meteoHandler;
    light::LightHandler lightHandler;
    i2c::I2CHandler i2cHandler;
    rtc::RTCHandler rtcHandler;
    screen::ScreenHandler screenHandler;

    dashboard::Handles dashboardHandles;
    console::ConsoleHandler consoleHandler;

    uint8_t convertRGBValueToBarHeight(uint8_t value)
    {
        return value * lcdConfig::maxBarHeight / ledConfig::maxColorValue;
    }

    // Час останньої команди RGB від STM. Після RGB_IDLE_TIMEOUT_MS без
    // нових команд показуємо секцію meteo замість RGB-сегмента.
    constexpr uint32_t RGB_IDLE_TIMEOUT_MS = 1000;
    uint64_t lastRgbCommandTime = 0;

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
        if (ledHandle.isOn())
        {
            lastRgbCommandTime = esp_timer_get_time() / 1000;
            dashboard::showRgbSection(screenHandler, dashboardHandles,
                                      ledHandle.getRed(), ledHandle.getGreen(), ledHandle.getBlue());
        }
        else if (dashboard::isRgbSectionVisible())
        {
            // LED вимкнули - одразу повертаємо секцію meteo.
            dashboard::showMeteoSection(screenHandler, dashboardHandles);
        }
        screenHandler.sendUpdates();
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
        constexpr int32_t NOT_SET = 0xFFFF;
        int32_t lastTemp = NOT_SET;
        uint32_t lastHum = NOT_SET;
        uint32_t lastPres = NOT_SET;
        // Початковий стан - "ще не оновлено": щоб перша перевірка виявила
        // відмінність і секцію було перемальовано за поточним статусом.
        bool meteoAvailable = true;

        while (true)
        {
            const bool meteoConnected = meteoHandler.getStatus() == meteo::Status::CONNECTED;

            int32_t temp = meteoHandler.getTempScaled();
            uint32_t hum = meteoHandler.getHumScaled();
            uint32_t pres = meteoHandler.getPresScaled();

            // Стан модуля змінився - перемальовуємо всю секцію.
            if (meteoConnected != meteoAvailable)
            {
                meteoAvailable = meteoConnected;
                // Поки показано RGB-сегмент, секцію meteo не чіпаємо -
                // інакше метео-значення намалюються поверх нього.
                if (!dashboard::isRgbSectionVisible())
                {
                    dashboard::updateMeteoSection(screenHandler, dashboardHandles,
                                                  temp / 10, temp % 10,
                                                  static_cast<int32_t>(hum / 10), hum % 10,
                                                  static_cast<int32_t>(pres), meteoAvailable);
                }
            }
            else if (meteoAvailable && !dashboard::isRgbSectionVisible())
            {
                if (temp != lastTemp)
                {
                    lastTemp = temp;
                    int32_t intPart = temp / 10;
                    uint16_t fracPart = temp % 10;
                    log_.i("temp int part: %d", intPart);
                    log_.i("temp frac part: %d", fracPart);
                    screenHandler.updateValueField(dashboardHandles.temp, intPart, fracPart);
                }

                if (hum != lastHum)
                {
                    lastHum = hum;
                    int32_t intPart = hum / 10;
                    uint16_t fracPart = hum % 10;
                    log_.i("hum int part: %d", intPart);
                    log_.i("hum frac part: %d", fracPart);
                    screenHandler.updateValueField(dashboardHandles.humid, intPart, fracPart);
                }

                if (pres != lastPres)
                {
                    lastPres = pres;
                    log_.i("pres int part: %d", pres);
                    screenHandler.updateValueField(dashboardHandles.pres, pres, 0);
                }
            }
            screenHandler.sendUpdates();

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
        bool isFirstRun = true;
        bool rtcAvailable = false;
        while (true)
        {
            // Читаємо час з RTC: цим же оновлюється стан підключення модуля.
            rtcHandler.update();
            const bool rtcConnected = rtcHandler.getStatus() == rtc::Status::CONNECTED;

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

            // Дата в форматі, який використовує dashboard.
            const uint8_t day = static_cast<uint8_t>(timeInfo.tm_mday);
            const uint8_t month = static_cast<uint8_t>(timeInfo.tm_mon + 1);
            const uint8_t year = static_cast<uint8_t>(timeInfo.tm_year - 100);

            // Секція дати: або дата, або повідомлення про відсутність RTC.
            // Перемальовуємо лише коли стан змінився або дата оновилася.
            const bool dateChanged = (day != currentValue.day ||
                                      month != currentValue.month ||
                                      year != currentValue.year);

            if (isFirstRun || rtcConnected != rtcAvailable || (rtcAvailable && dateChanged))
            {
                rtcAvailable = rtcConnected;
                currentValue.day = day;
                currentValue.month = month;
                currentValue.year = year;
                dashboard::updateDateSection(screenHandler, dashboardHandles,
                                             currentValue.day,
                                             currentValue.month,
                                             currentValue.year,
                                             rtcAvailable);
            }

            if (timeInfo.tm_hour != currentValue.hours || isFirstRun)
            {
                currentValue.hours = static_cast<uint8_t>(timeInfo.tm_hour);
                screenHandler.updateValueField(dashboardHandles.hours, currentValue.hours, 0);
            }

            if (timeInfo.tm_min != currentValue.minutes || isFirstRun)
            {
                currentValue.minutes = static_cast<uint8_t>(timeInfo.tm_min);
                screenHandler.updateValueField(dashboardHandles.minutes, currentValue.minutes, 0);
            }

            if (timeInfo.tm_sec != currentValue.seconds || isFirstRun)
            {
                currentValue.seconds = static_cast<uint8_t>(timeInfo.tm_sec);
                screenHandler.updateValueField(dashboardHandles.seconds, currentValue.seconds, 0);
            }
            isFirstRun = false;
            screenHandler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    // Слідкує за бездіяльністю RGB-керування: через 1 секунду після останньої
    // команди повертаємо на екрані секцію meteo.
    void updateRgbSectionTimeoutTask(void *pvParams)
    {
        while (true)
        {
            const uint64_t now = esp_timer_get_time() / 1000;
            if (dashboard::isRgbSectionVisible() && (now - lastRgbCommandTime) >= RGB_IDLE_TIMEOUT_MS)
            {
                log_.i("RGB idle timeout, returning to meteo section");
                dashboard::showMeteoSection(screenHandler, dashboardHandles);
                screenHandler.sendUpdates();
            }
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }

    void updateLightValueOnScreenTask(void *pvParams)
    {
        log_.i_always("== updateLightValueOnScreenTask ==");
        uint32_t lastLightValue = 0;
        // Початковий стан - "ще не оновлено": щоб перша перевірка виявила
        // відмінність і секцію було перемальовано за поточним статусом.
        bool lightAvailable = true;
        while (true)
        {
            screenHandler.sendUpdates();
            const bool lightConnected = lightHandler.getStatus() == light::Status::CONNECTED;
            uint32_t lightValue = lightHandler.getValue();

            // Стан модуля змінився - перемальовуємо секцію.
            if (lightConnected != lightAvailable)
            {
                lightAvailable = lightConnected;
                dashboard::updateLightSection(screenHandler, dashboardHandles, lightValue, lightAvailable);
                // Без даних бар порожній.
                screenHandler.updateValueBar(dashboardHandles.lightBar, lightAvailable ? lightValue : 0);
                lastLightValue = lightValue;
            }
            else if (lightAvailable && lightValue != lastLightValue)
            {
                log_.i("Light value update: %u", lightValue);
                screenHandler.updateValueField(dashboardHandles.light, lightValue, 0);
                screenHandler.updateValueBar(dashboardHandles.lightBar, lightValue);
                lastLightValue = lightValue;
            }
            screenHandler.sendUpdates();
            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    void onUserCommand(console::Command cmd)
    {
        switch (cmd)
        {
        case console::Command::HELP:
            log_.i("Here is some help!");
            break;
        case console::Command::SET_DATETIME:
            ESP_LOGI("CMD", "Enter new date and time in the following format: YYYY-MM-DD HH:mm:ss");
            consoleHandler.setInputMode(console::InputMode::INPUT);
            break;
        default:
            break;
        }
    }
    void onUserInput(const char *line)
    {
        log_.i("User line is %s", line);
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
            rtcHandler.syncSystemTime();
        }
        else
        {
            ESP_LOGE("CMD", "Invalid format for the date/time: YYYY-MM-DD HH:mm:ss");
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

    screenHandler.init(&i2cHandler);
    dashboardHandles = dashboard::init(screenHandler);
    screenHandler.sendUpdates();

    meteoHandler.init(&i2cHandler, meteoHandlerConfig);

    lightHandler.init(&i2cHandler);
    rtcHandler.init(&i2cHandler);

    // i2cHandler.scan();

    consoleHandler.init();
    consoleHandler.setCallbackOnCommand(&onUserCommand);
    consoleHandler.setCallbackOnInput(&onUserInput);

    rtcHandler.update();

    if (xTaskCreate(&updateMeteo, "UpdateMeteo", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }

    if (xTaskCreate(&updateDateTime, "UpdateTime", 4096, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateLightValueOnScreenTask, "UpdateLightValue", 2048, NULL, 2, NULL) != pdPASS)
    {
        abort();
    }
    if (xTaskCreate(&updateRgbSectionTimeoutTask, "RgbTimeout", 2048, NULL, 2, NULL) != pdPASS)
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