#include "rtc.hpp"
#include "config.hpp"
#include "logger.hpp"
#include <time.h>
#include <sys/time.h>
#include "helpers.hpp"

namespace rtc
{
    RTCHandler::RTCHandler(i2c::I2CHandler &bus)
        : device_{bus, rtcConfig::i2cAddress} {}

    void RTCHandler::init()
    {
        if (!device_.init())
        {
            abort();
        }

        log_.i("RTC module has been successfully initialized");
    }

    void RTCHandler::resetAndRun()
    {
        uint8_t data[2] = {secondsAddr_, 0x00};
        device_.transmit(data, sizeof(data));
    }

    void RTCHandler::update()
    {
        uint8_t read_buf[7] = {};
        esp_err_t ret = device_.transmitReceive(&secondsAddr_, 1, read_buf, sizeof(read_buf));
        if (ret != ESP_OK)
        {
            log_.e("Error while trying to update time: %s", esp_err_to_name(ret));
            ++errorCount_;
            if (errorCount_ >= MAX_ERROR_COUNT && status_ != i2c::Status::DISCONNECTED)
            {
                status_ = i2c::Status::DISCONNECTED;
                log_.e("RTC module is not responding");
            }
            return;
        }

        errorCount_ = 0;
        if (status_ != i2c::Status::CONNECTED)
        {
            status_ = i2c::Status::CONNECTED;
            log_.i("RTC module has been connected");
        }

        time_.seconds = helpers::bcdToValue(read_buf[0]);
        time_.minutes = helpers::bcdToValue(read_buf[1]);
        time_.hours = helpers::bcdToValue(read_buf[2]);
        time_.day = helpers::bcdToValue(read_buf[4]);
        time_.month = helpers::bcdToValue(read_buf[5]);
        time_.year = helpers::bcdToValue(read_buf[6]);
        log_.i("DateTime: %d-%d-%d %s%d:%s%d:%s%d", time_.year, time_.month, time_.day, time_.hours < 10 ? "0" : "", time_.hours, time_.minutes < 10 ? "0" : "", time_.minutes, time_.seconds < 10 ? "0" : "", time_.seconds);

        tm timeInfo = {};
        timeInfo.tm_sec = time_.seconds;
        timeInfo.tm_min = time_.minutes;
        timeInfo.tm_hour = time_.hours;
        timeInfo.tm_mday = time_.day;
        timeInfo.tm_mon = time_.month - 1;
        timeInfo.tm_year = 2000 + time_.year - 1900;
        systemTime_ = mktime(&timeInfo);
    }

    void RTCHandler::syncSystemTime()
    {
        const timeval systemTime = {
            .tv_sec = systemTime_,
            .tv_usec = 0,
        };
        settimeofday(&systemTime, nullptr);
        systemTimeSet_ = true;
        log_.i("System time has been synced: %lld", static_cast<long long>(systemTime_));
    }

    bool RTCHandler::isSystemTimeSet() const
    {
        return systemTimeSet_;
    }

    void RTCHandler::setTime(uint8_t *data)
    {
        device_.transmit(data, 8);
    }

    i2c::Status RTCHandler::getStatus() const
    {
        return status_;
    }
}