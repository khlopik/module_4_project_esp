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
        void init(i2c::I2CHandler *i2cHandler);
        void sendCommand(uint8_t cmd);
        void startContinuousMeasurement();
        static void updateValueTask(void *pvParams);
        void updateValueLoop();
        uint32_t getValue() const;


    private:
        static constexpr int I2C_TIMEOUT = 500;

        i2c::I2CHandler *i2cHandler_ = nullptr;
        i2c_master_dev_handle_t devHandle_ = nullptr;
        uint32_t value_ = 0;
        logger::Logger log_{"LIGHT", logger::LogLevel::ERRORS};
    };
}