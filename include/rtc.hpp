#pragma once

// #include "driver/i2c_master.h"
#include <time.h>
#include "i2c.hpp"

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
        void init(i2c::I2CHandler *i2cHandler);
        void resetAndRun();
        void update();
        void setTime(uint8_t *data);
        void printTime();

    private:
        // Таймаут I2C-операцій у мілісекундах (як очікує драйвер i2c_master).
        static constexpr int TIMEOUT = 500;

        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_;
        uint8_t secondsAddr_ = 0x00;
        uint8_t seconds_;
        DateTime time_;
        time_t systemTime_;
    };
}