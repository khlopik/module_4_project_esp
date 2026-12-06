#include "light.hpp"
#include "config.hpp"

namespace light
{
    void LightHandler::init(i2c::I2CHandler *i2cHandler)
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
        devConfig.device_address = lightConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(i2cHandler_->getMasterBus(), &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            log_.e("Initialization has failed!");
            return;
        }
        else
        {
            log_.i("Initialization successful");
        }

        startContinuousMeasurement();
        vTaskDelay(pdMS_TO_TICKS(200)); // wait for the first measurement to be done
        if (xTaskCreate(updateValueTask, "Update Light Value", 2048, this, 3, NULL) != pdTRUE)
        {
            log_.e("Failed to create update value task!");
            abort();
        }
    }

    void LightHandler::sendCommand(uint8_t cmd)
    {
        if (!devHandle_)
        {
            log_.e("The light sensor device has not been initialized!");
            return;
        }

        uint8_t commands[1] = {cmd};

        esp_err_t ret;
        ret = i2cHandler_->transmit(devHandle_, commands, sizeof(commands), I2C_TIMEOUT);
        if (ret != ESP_OK)
        {
            log_.e("Sending command has been failed!");
        }
    }

    void LightHandler::startContinuousMeasurement()
    {
        sendCommand(light::cmd::CONTINUOUS_HIGH_RES_MODE);
    }

    void LightHandler::updateValueTask(void *pvParams)
    {
        LightHandler *handler = static_cast<LightHandler *>(pvParams);
        if (handler)
        {
            handler->updateValueLoop();
        }
        vTaskDelete(NULL);
    }

    void LightHandler::updateValueLoop()
    {
        while (true)
        {
            uint8_t data[2] = {0};
            esp_err_t ret = i2cHandler_->receive(devHandle_, data, sizeof(data), I2C_TIMEOUT);
            if (ret != ESP_OK)
            {
                log_.e("Failed to send read request!");
                vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
                continue;
            }

            log_.i("Received data: 0x%02X 0x%02X", data[0], data[1]);
            uint32_t rawValue = (static_cast<uint32_t>(data[0]) << 8) | static_cast<uint32_t>(data[1]);
            value_ = static_cast<uint32_t>(rawValue) / 1.2; // Convert raw value to lux
            log_.i("Light value: %u", value_);

            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    uint32_t LightHandler::getValue() const
    {
        return value_;
    }
}