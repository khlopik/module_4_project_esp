#pragma once

#include <time.h>
#include "i2c.hpp"
#include "logger.hpp"

namespace rtc
{
    uint8_t valueToBcd(uint8_t value);

    struct DateTime
    {
        uint8_t hours;
        uint8_t minutes;
        uint8_t seconds;
        uint8_t day;
        uint8_t month;
        uint8_t year;
    };

    class RTCHandler
    {
    public:
        explicit RTCHandler(i2c::I2CHandler &bus);
        void init();
        void resetAndRun();
        void update();
        void setTime(uint8_t *data);
        i2c::Status getStatus() const;
        // Чи системний час уже був встановлений (синхронізацією або вручну).
        bool isSystemTimeSet() const;
        // Переносить час, прочитаний з модуля, у системний час.
        void syncSystemTime();

    private:
        // Кількість невдалих спроб поспіль, після яких модуль вважається відсутнім.
        static constexpr uint8_t MAX_ERROR_COUNT = 3;

        i2c::I2CDevice device_;
        uint8_t secondsAddr_ = 0x00;
        uint8_t seconds_;
        DateTime time_;
        time_t systemTime_;
        i2c::Status status_ = i2c::Status::UNKNOWN;
        uint8_t errorCount_ = 0;
        bool systemTimeSet_ = false;
        logger::Logger log_{"RTC", logger::LogLevel::SILENT};
    };
}