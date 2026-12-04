#include "rtc.hpp"
#include "config.hpp"
#include "esp_log.h"
#include <time.h>
#include <sys/time.h>
#include "helpers.hpp"
// #include "i2c.hpp"

namespace
{
    const char *TAG = "RTC";
} // namespace

namespace rtc
{
    void RTCHandler::init(i2c::I2CHandler *i2cHandler)
    {
        i2cHandler_ = i2cHandler;
        if (!i2cHandler_)
        {
            ESP_LOGE(TAG, "i2cHandler has not been passed!");
            return;
        }
        i2c_device_config_t dev_config = {};
        dev_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        dev_config.device_address = 0x68;
        dev_config.scl_speed_hz = i2cConfig::clockSpeedHz;

        ESP_ERROR_CHECK(i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &dev_config, &devHandle_));

        if (!devHandle_)
        {
            ESP_LOGE(TAG, "RTC module has not been initialized");
        }
        else
        {
            ESP_LOGI(TAG, "RTC module has been successfully initialized");
        }
    }

    void RTCHandler::resetAndRun()
    {
        uint8_t data[2] = {secondsAddr_, 0x00};
        i2cHandler_->transmit(devHandle_, data, 2, TIMEOUT);
    }

    void RTCHandler::update()
    {
        uint8_t read_buf[7] = {};
        esp_err_t ret = i2cHandler_->transmitReceive(devHandle_, &secondsAddr_, 1, read_buf, sizeof(read_buf), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Error while trying to update time: %d", ret);
            return;
        }
        time_.seconds = helpers::bcdToValue(read_buf[0]);
        time_.minutes = helpers::bcdToValue(read_buf[1]);
        time_.hours = helpers::bcdToValue(read_buf[2]);
        time_.day = helpers::bcdToValue(read_buf[4]);
        time_.month = helpers::bcdToValue(read_buf[5]);
        time_.year = helpers::bcdToValue(read_buf[6]);
        ESP_LOGI(TAG, "DateTime: %d-%d-%d %s%d:%s%d:%s%d", time_.year, time_.month, time_.day, time_.hours < 10 ? "0" : "", time_.hours, time_.minutes < 10 ? "0" : "", time_.minutes, time_.seconds < 10 ? "0" : "", time_.seconds);
        tm timeInfo = {};
        timeInfo.tm_sec = time_.seconds;
        timeInfo.tm_min = time_.minutes;
        timeInfo.tm_hour = time_.hours;
        timeInfo.tm_mday = time_.day;
        timeInfo.tm_mon = time_.month - 1;
        timeInfo.tm_year = 2000 + time_.year - 1900;
        systemTime_ = mktime(&timeInfo);
        const timeval systemTime = {
            .tv_sec = systemTime_,
            .tv_usec = 0,
        };
        settimeofday(&systemTime, nullptr);
    }

    void RTCHandler::setTime(uint8_t *data)
    {
        i2cHandler_->transmit(devHandle_, data, 8, TIMEOUT);
    }

    void RTCHandler::printTime()
    {
        time_t currentTime;
        time(&currentTime);
        tm timeInfo = {};
        localtime_r(&currentTime, &timeInfo);
        ESP_LOGI(TAG, "DateTime: %d-%d-%d %s%d:%s%d:%s%d", timeInfo.tm_year, timeInfo.tm_mon + 1, timeInfo.tm_mday, timeInfo.tm_hour < 10 ? "0" : "", timeInfo.tm_hour, timeInfo.tm_min < 10 ? "0" : "", timeInfo.tm_min, timeInfo.tm_sec < 10 ? "0" : "", timeInfo.tm_sec);
    }
}