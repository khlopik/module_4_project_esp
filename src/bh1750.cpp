#include "bh1750.hpp"
#include "config.hpp"
#include <esp_log.h>

namespace
{
    const char *TAG = "BH1750";
    const bool kEnableFileLogs = false;

#define debugLog(fmt, ...)                     \
    do                                         \
    {                                          \
        if (kEnableFileLogs)                   \
        {                                      \
            ESP_LOGI(TAG, fmt, ##__VA_ARGS__); \
        }                                      \
    } while (0)
}

namespace bh1750
{
    void BH1750Handler::init(i2c_master_bus_handle_t masterBus)
    {
        debugLog("== init() ==");
        i2c_device_config_t devConfig = {};
        devConfig.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        devConfig.device_address = lightConfig::i2cAddress;
        devConfig.scl_speed_hz = i2cConfig::clockSpeedHz;

        esp_err_t ret;
        ret = i2c_master_bus_add_device(masterBus, &devConfig, &devHandle_);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Initialization has failed!");
            return;
        }
        else
        {
            debugLog("Initialization successful");
        }

        startContinuousMeasurement();
        vTaskDelay(pdMS_TO_TICKS(200)); // wait for the first measurement to be done
        if (xTaskCreate(updateValueTask, "Update Light Value", 2048, this, 3, NULL) != pdTRUE)
        {
            ESP_LOGE(TAG, "Failed to create update value task!");
            abort();
        }
    }

    void BH1750Handler::sendCommand(uint8_t cmd)
    {
        if (!devHandle_)
        {
            ESP_LOGE(TAG, "The sdd1306 device has not been initialized!");
            return;
        }

        uint8_t commands[1] = {cmd};

        esp_err_t ret;
        ret = i2c_master_transmit(devHandle_, commands, sizeof(commands), TIMEOUT);
        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Sending command has been failed!");
        }
    }

    void BH1750Handler::startContinuousMeasurement()
    {
        sendCommand(bh1750::cmd::CONTINUOUS_HIGH_RES_MODE);
    }

    void BH1750Handler::updateValueTask(void *pvParams)
    {
        BH1750Handler *handler = static_cast<BH1750Handler *>(pvParams);
        if (handler)
        {
            handler->updateValueLoop();
        }
        vTaskDelete(NULL);
    }

    void BH1750Handler::updateValueLoop()
    {
        while (true)
        {
            uint8_t data[2] = {0};
            esp_err_t ret = i2c_master_receive(devHandle_, data, sizeof(data), TIMEOUT); // Send a read request
            if (ret != ESP_OK)
            {
                ESP_LOGE(TAG, "Failed to send read request!");
                vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
                continue;
            }

            debugLog("Received data: 0x%02X 0x%02X", data[0], data[1]);
            uint32_t rawValue = (static_cast<uint32_t>(data[0]) << 8) | static_cast<uint32_t>(data[1]);
            value_ = static_cast<uint32_t>(rawValue) / 1.2; // Convert raw value to lux
            debugLog("Light value: %u", value_);

            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    uint32_t BH1750Handler::getValue() const
    {
        return value_;
    }
}