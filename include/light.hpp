#pragma once

#include "i2c.hpp"
#include "logger.hpp"

namespace light
{
    namespace cmd
    {
        constexpr uint8_t POWER_DOWN = 0x00;
        constexpr uint8_t POWER_ON = 0x01;
        constexpr uint8_t RESET = 0x07;
        constexpr uint8_t CONTINUOUS_HIGH_RES_MODE = 0x10;
        constexpr uint8_t CONTINUOUS_HIGH_RES_MODE_2 = 0x11;
        constexpr uint8_t CONTINUOUS_LOW_RES_MODE = 0x13;
        constexpr uint8_t ONE_TIME_HIGH_RES_MODE = 0x20;
        constexpr uint8_t ONE_TIME_HIGH_RES_MODE_2 = 0x21;
        constexpr uint8_t ONE_TIME_LOW_RES_MODE = 0x23;
    }

    class LightHandler
    {
    public:
        explicit LightHandler(i2c::I2CHandler &bus);
        void init();
        uint32_t getValue() const;
        i2c::Status getStatus() const;

    private:
        static void updateValueTask(void *pvParams);
        void updateValueLoop();
        bool sendCommand(uint8_t cmd);
        // Виконує початкове налаштування датчика. Повертає false, якщо датчик
        // не відповідає.
        bool initializeSensor();
        // Читає поточне значення освітленості. Повертає false, якщо читання
        // не вдалося.
        bool readValue();
        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;
        // Інтервал між спробами ініціалізувати датчик, якщо він не відповідає.
        static constexpr uint16_t INIT_RETRY_INTERVAL_MS = 2000;

        i2c::I2CDevice device_;
        uint32_t value_ = 0;
        i2c::Status status_ = i2c::Status::UNKNOWN;
        uint8_t errorCount_ = 0;
        logger::Logger log_{"LIGHT", logger::LogLevel::ERRORS};
    };
}