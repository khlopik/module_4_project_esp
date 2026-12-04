#include "meteo.hpp"
#include "i2c_bus.h"
#include "bme280.h"
#include "config.hpp"
#include "freertos/FreeRTOS.h"
#include <cmath>
#include <array>
#include <algorithm>
#include "helpers.hpp"
#include <cstdlib>
#include "helpers.hpp"

namespace meteo
{
    void MeteoHandler::init(i2c::I2CHandler *i2cHandler, const MeteoConfig &config)
    {
        log_.i("== init() ==");
        i2cHandler_ = i2cHandler;
        if (!i2cHandler_)
        {
            log_.e("i2cHandler has not been passed!");
            return;
        }
        i2c_device_config_t devConfig = {};
        devConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        devConfig.device_address = meteoConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            log_.e("Initialization has failed!");
            return;
        }

        tempDecimalPlaces_ = config.tempDecimalPlaces;
        humidDecimalPlaces_ = config.humidDecimalPlaces;
        pressureDecimalPlaces_ = config.pressureDecimalPlaces;

        vTaskDelay(pdMS_TO_TICKS(10));
        uint8_t sendData[2] = {reg::CHIP_ID};
        uint8_t receiveData[1];
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred: %s", esp_err_to_name(ret));
            return;
        }
        log_.i("ChipID: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));

        vTaskDelay(pdMS_TO_TICKS(10));
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred: %s", esp_err_to_name(ret));
            return;
        }
        log_.i("ChipID (try2): 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));

        sendData[0] = reg::STATUS;
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("STATUS: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        bool isCalReady = (receiveData[0] & 1u) == 0;
        log_.i("Is Calibration copied: %s", isCalReady ? "TRUE" : "FALSE");
        sendData[0] = reg::CAL_DATA_BLOCK1;
        uint8_t calibDataBlock1[26];
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, calibDataBlock1, 26);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        sendData[0] = reg::CAL_DATA_BLOCK2;
        uint8_t calibDataBlock2[7];
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, calibDataBlock2, 7);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        sendData[0] = reg::CONFIG;
        sendData[1] = 0x80;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CONFIG Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CONFIG: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        sendData[0] = reg::CTRL_HUM;
        sendData[1] = 0x01;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CTRL_HUM Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CTRL_HUM: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));

        sendData[0] = reg::CTRL_MEAS;
        sendData[1] = 0x27;
        ret = i2cHandler_->transmit(devHandle_, sendData, 2);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CTRL_MEAS Saved");
        ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 1);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        log_.i("CTRL_MEAS: 0b" BYTE_TO_BINARY_PATTERN, BYTE_TO_BINARY(receiveData[0]));
        assignCalibDataBlock1(calibDataBlock1);
        assignCalibDataBlock2(calibDataBlock2);

        updateValues();

        if (xTaskCreate(updateTask, "Log Meteo", 2048, this, 3, NULL) != pdPASS)
        {
            abort();
        }
    }

    void MeteoHandler::assignCalibDataBlock1(uint8_t *data)
    {
        if (!data)
        {
            log_.e("No calibration data!");
            return;
        }
        calibData_.dig_T1 = static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8 | data[0]);
        calibData_.dig_T2 = static_cast<int16_t>(static_cast<uint16_t>(data[3]) << 8 | data[2]);
        calibData_.dig_T3 = static_cast<int16_t>(static_cast<uint16_t>(data[5]) << 8 | data[4]);
        calibData_.dig_P1 = static_cast<uint16_t>(static_cast<uint16_t>(data[7]) << 8 | data[6]);
        calibData_.dig_P2 = static_cast<int16_t>(static_cast<uint16_t>(data[9]) << 8 | data[8]);
        calibData_.dig_P3 = static_cast<int16_t>(static_cast<uint16_t>(data[11]) << 8 | data[10]);
        calibData_.dig_P4 = static_cast<int16_t>(static_cast<uint16_t>(data[13]) << 8 | data[12]);
        calibData_.dig_P5 = static_cast<int16_t>(static_cast<uint16_t>(data[15]) << 8 | data[14]);
        calibData_.dig_P6 = static_cast<int16_t>(static_cast<uint16_t>(data[17]) << 8 | data[16]);
        calibData_.dig_P7 = static_cast<int16_t>(static_cast<uint16_t>(data[19]) << 8 | data[18]);
        calibData_.dig_P8 = static_cast<int16_t>(static_cast<uint16_t>(data[21]) << 8 | data[20]);
        calibData_.dig_P9 = static_cast<int16_t>(static_cast<uint16_t>(data[23]) << 8 | data[22]);
        calibData_.dig_H1 = static_cast<uint8_t>(data[25]);
    }

    void MeteoHandler::assignCalibDataBlock2(uint8_t *data)
    {
        calibData_.dig_H2 = static_cast<int16_t>(static_cast<uint16_t>(data[1]) << 8 | data[0]);
        calibData_.dig_H3 = static_cast<uint8_t>(data[2]);

        const uint16_t rawH412 = static_cast<uint16_t>(
            (static_cast<uint16_t>(data[3]) << 4) | (static_cast<uint16_t>(data[4]) & 0x0Fu));
        const uint16_t extendedH4 = ((rawH412 & 0x0800u) != 0u)
                                        ? static_cast<uint16_t>(rawH412 | 0xF000u)
                                        : rawH412;
        calibData_.dig_H4 = static_cast<int16_t>(extendedH4);

        const uint16_t rawH512 = static_cast<uint16_t>(
            (static_cast<uint16_t>(data[5]) << 4) | (static_cast<uint16_t>(data[4]) >> 4));
        const uint16_t extendedH5 = ((rawH512 & 0x0800u) != 0u)
                                        ? static_cast<uint16_t>(rawH512 | 0xF000u)
                                        : rawH512;
        calibData_.dig_H5 = static_cast<int16_t>(extendedH5);
        calibData_.dig_H6 = static_cast<int8_t>(data[6]);
    }

    void MeteoHandler::updateValues()
    {
        uint8_t sendData[1] = {reg::RAW_DATA};
        uint8_t receiveData[8];
        esp_err_t ret = i2cHandler_->transmitReceive(devHandle_, sendData, 1, receiveData, 8);
        if (ret != ESP_OK)
        {
            log_.e("Some error occurred!");
            return;
        }
        for (uint8_t i = 0; i < 8; ++i)
        {
            log_.i("receiveData[%d]: b8=0x%02" PRIX8, i, receiveData[i]);
        }
        int32_t adc_P = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[0]) << 12) |
            (static_cast<uint32_t>(receiveData[1]) << 4) |
            static_cast<uint32_t>(receiveData[2] >> 4));

        int32_t adc_T = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[3]) << 12) |
            (static_cast<uint32_t>(receiveData[4]) << 4) |
            static_cast<uint32_t>(receiveData[5] >> 4));

        int32_t adc_H = static_cast<int32_t>(
            (static_cast<uint32_t>(receiveData[6]) << 8) |
            static_cast<uint32_t>(receiveData[7]));

        int32_t temp = BME280_compensate_T_int32(adc_T);
        uint32_t pres = BME280_compensate_P_int64(adc_P);
        uint32_t hum = bme280_compensate_H_int32(adc_H);

        tempScaled_ = helpers::roundDiv10(temp);
        humidScaled_ = (hum * 10) / (1024);
        constexpr uint32_t presK = 256 * 100 / meteoConfig::gPaToMmHg;
        pressureScaled_ = pres / presK;
        log_.i("adc_P: i32=%" PRId32, adc_P);
        log_.i("adc_T: i32=%" PRId32, adc_T);
        log_.i("adc_H: i32=%" PRId32, adc_H);

        log_.i("t_fine_: i32=%" PRId32, t_fine_);

        log_.i("temp: i32=%" PRId32, temp);
        log_.i("pres: u32=%" PRId32, pres);
        log_.i("hum: u32=%" PRId32, hum);

        log_.i("dig_T1: u32=%" PRId32, calibData_.dig_T1);
        log_.i("dig_T2: i32=%" PRId32, calibData_.dig_T2);
        log_.i("dig_T3: i32=%" PRId32, calibData_.dig_T3);
    }

    BME280_S32_t MeteoHandler::BME280_compensate_T_int32(BME280_S32_t adc_T)
    {
        BME280_S32_t var1, var2, T;
        var1 = ((((adc_T >> 3) - (static_cast<BME280_S32_t>(calibData_.dig_T1) << 1))) * (static_cast<BME280_S32_t>(calibData_.dig_T2))) >> 11;
        var2 = (((((adc_T >> 4) - (static_cast<BME280_S32_t>(calibData_.dig_T1))) * ((adc_T >> 4) - (static_cast<BME280_S32_t>(calibData_.dig_T1)))) >> 12) * (static_cast<BME280_S32_t>(calibData_.dig_T3))) >> 14;
        t_fine_ = var1 + var2;
        T = (t_fine_ * 5 + 128) >> 8;
        return T;
    }

    BME280_U32_t MeteoHandler::BME280_compensate_P_int64(BME280_S32_t adc_P)
    {
        BME280_S64_t var1, var2, p;
        var1 = (static_cast<BME280_S64_t>(t_fine_)) - 128000;
        var2 = var1 * var1 * static_cast<BME280_S64_t>(calibData_.dig_P6);
        var2 = var2 + ((var1 * static_cast<BME280_S64_t>(calibData_.dig_P5)) << 17);
        var2 = var2 + ((static_cast<BME280_S64_t>(calibData_.dig_P4)) << 35);
        var1 = ((var1 * var1 * static_cast<BME280_S64_t>(calibData_.dig_P3)) >> 8) + ((var1 * static_cast<BME280_S64_t>(calibData_.dig_P2)) << 12);
        var1 = ((((static_cast<BME280_S64_t>(1)) << 47) + var1)) * (static_cast<BME280_S64_t>(calibData_.dig_P1)) >> 33;
        if (var1 == 0)
        {
            return 0;
        }
        p = 1048576 - adc_P;
        p = (((p << 31) - var2) * 3125) / var1;
        var1 = ((static_cast<BME280_S64_t>(calibData_.dig_P9)) * (p >> 13) * (p >> 13)) >> 25;
        var2 = ((static_cast<BME280_S64_t>(calibData_.dig_P8)) * p) >> 19;
        p = ((p + var1 + var2) >> 8) + ((static_cast<BME280_S64_t>(calibData_.dig_P7)) << 4);
        return static_cast<BME280_U32_t>(p);
    }

    BME280_U32_t MeteoHandler::bme280_compensate_H_int32(BME280_S32_t adc_H)
    {
        BME280_S32_t v_x1_u32r;
        v_x1_u32r = (t_fine_ - (static_cast<BME280_S32_t>(76800)));
        v_x1_u32r = (((((adc_H << 14) - ((static_cast<BME280_S32_t>(calibData_.dig_H4)) << 20) - ((static_cast<BME280_S32_t>(calibData_.dig_H5)) * v_x1_u32r)) +
                       (static_cast<BME280_S32_t>(16384))) >>
                      15) *
                     (((((((v_x1_u32r * (static_cast<BME280_S32_t>(calibData_.dig_H6))) >> 10) *
                          (((v_x1_u32r * (static_cast<BME280_S32_t>(calibData_.dig_H3))) >> 11) + (static_cast<BME280_S32_t>(32768)))) >>
                         10) +
                        (static_cast<BME280_S32_t>(2097152))) *
                           (static_cast<BME280_S32_t>(calibData_.dig_H2)) +
                       8192) >>
                      14));
        v_x1_u32r = (v_x1_u32r - (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) * (static_cast<BME280_S32_t>(calibData_.dig_H1))) >> 4));
        v_x1_u32r = (v_x1_u32r < 0 ? 0 : v_x1_u32r);
        v_x1_u32r = (v_x1_u32r > 419430400 ? 419430400 : v_x1_u32r);
        return (BME280_U32_t)(v_x1_u32r >> 12);
    }

    int32_t MeteoHandler::getTempScaled()
    {
        return tempScaled_;
    }

    uint32_t MeteoHandler::getHumScaled()
    {
        return humidScaled_;
    }

    uint32_t MeteoHandler::getPresScaled()
    {
        return pressureScaled_;
    }

    void MeteoHandler::setCallbackOnTemperatureUpdate(EventCallback cb)
    {
        onTempUpdateCb_ = cb;
    };
    void MeteoHandler::setCallbackOnHumidityUpdate(EventCallback cb)
    {
        onHumidUpdateCb_ = cb;
    };
    void MeteoHandler::setCallbackOnPressureUpdate(EventCallback cb)
    {
        onPressUpdateCb_ = cb;
    };

    void MeteoHandler::updateTask(void *pvParams)
    {
        auto *self = static_cast<MeteoHandler *>(pvParams);
        if (self)
        {
            self->updateLoop();
        }
        vTaskDelete(NULL);
    }

    void MeteoHandler::updateTemperature()
    {
        float value = 0.0f;
        if (bme280_read_temperature(bme280_, &value) != ESP_OK)
        {
            log_.e("No Temperature update!");
            return;
        }

        log_.i("Temperature value: %f", value);
        int32_t roundedValue = lroundf(value * static_cast<float>(helpers::pow10_u32(tempDecimalPlaces_)));
        log_.i("Temperature roundedValue: %d", roundedValue);
        if (roundedValue == tempScaled_)
            return;

        tempScaled_ = roundedValue;
        if (onTempUpdateCb_)
        {
            uint8_t intPart = static_cast<uint8_t>(tempScaled_ / helpers::pow10_u32(tempDecimalPlaces_));
            const uint32_t absScaled = static_cast<uint32_t>(tempScaled_ < 0 ? -tempScaled_ : tempScaled_);
            uint8_t fracPart = static_cast<uint8_t>(absScaled % helpers::pow10_u32(tempDecimalPlaces_));
            onTempUpdateCb_(intPart, fracPart);
        }
    }

    void MeteoHandler::updateHumidity()
    {
        float value = 0.0f;
        if (bme280_read_humidity(bme280_, &value) != ESP_OK)
        {
            log_.e("No Humidity update!");
            return;
        }

        log_.i("Humidity value: %f", value);

        int32_t roundedValue = lroundf(value * static_cast<float>(helpers::pow10_u32(humidDecimalPlaces_)));
        log_.i("Humidity roundedValue: %d", roundedValue);
        if (roundedValue == humidScaled_)
            return;

        humidScaled_ = roundedValue;
        if (onHumidUpdateCb_)
        {
            uint8_t intPart = static_cast<uint8_t>(humidScaled_ / helpers::pow10_u32(humidDecimalPlaces_));
            const uint32_t absScaled = static_cast<uint32_t>(humidScaled_ < 0 ? -humidScaled_ : humidScaled_);
            uint8_t fracPart = static_cast<uint8_t>(absScaled % helpers::pow10_u32(humidDecimalPlaces_));
            onHumidUpdateCb_(intPart, fracPart);
        }
    }

    void MeteoHandler::updatePressure()
    {
        float value = 0.0f;
        if (bme280_read_pressure(bme280_, &value) != ESP_OK)
        {
            log_.e("No Pressure update!");
            return;
        }
        value = value * meteoConfig::gPaToMmHg; // Convert hPa to mmHg
        log_.i("Pressure value: %f", value);

        int32_t roundedValue = lroundf(value * static_cast<float>(helpers::pow10_u32(pressureDecimalPlaces_)));
        log_.i("Pressure roundedValue: %d", roundedValue);
        if (roundedValue == pressureScaled_)
            return;

        pressureScaled_ = roundedValue;
        if (onPressUpdateCb_)
        {
            uint16_t intPart = static_cast<uint16_t>(pressureScaled_ / helpers::pow10_u32(pressureDecimalPlaces_));
            log_.i("Pressure intPart: %d", intPart);
            const uint32_t absScaled = static_cast<uint32_t>(pressureScaled_ < 0 ? -pressureScaled_ : pressureScaled_);
            uint16_t fracPart = static_cast<uint16_t>(absScaled % helpers::pow10_u32(pressureDecimalPlaces_));
            log_.i("Pressure fracPart: %d", fracPart);
            onPressUpdateCb_(intPart, fracPart);
        }
    }

    void MeteoHandler::updateLoop()
    {
        while (true)
        {
            updateValues();
            vTaskDelay(pdMS_TO_TICKS(meteoConfig::refreshIntervalMs));
        }
    }

    // temp: -99.99 .. 99.99 (6 chars max + \0)
    // humidity: 0 .. 100.00 (6 chars max + \0)
    // pressure: 0 .. 9999 (4 chars max + \0)
    string_value_t MeteoHandler::convertValueToString(int32_t value, Format format, Unit unit) const
    {
        value = std::clamp<int32_t>(value, -9999, 99999);
        string_value_t buf{};
        const char *unitStr = unitToString(unit);
        const char *sign = (value < 0) ? "-" : "";
        uint32_t abs_val = (value < 0) ? -static_cast<uint32_t>(value)
                                       : static_cast<uint32_t>(value);

        if (format == Format::Integer)
        {
            snprintf(buf.data(), buf.size(), "%s%lu%s", sign,
                     static_cast<unsigned long>(abs_val), unitStr);
        }
        else if (format == Format::TwoDecimals)
        {
            uint32_t int_part = abs_val / 100;
            uint32_t frac_part = abs_val % 100;

            snprintf(buf.data(), buf.size(), "%s%lu.%02lu%s", sign,
                     static_cast<unsigned long>(int_part),
                     static_cast<unsigned long>(frac_part), unitStr);
        }

        return buf;
    }
} // namespace meteo