#include "i2c.hpp"
#include "driver/i2c_master.h"
#include "config.hpp"
#include "esp_log.h"
#include "freertos_mutex.hpp"
#include <cstdlib>

namespace i2c
{
    namespace
    {
        // Переводить таймаут у мілісекундах у кількість тіків для очікування мьютекса.
        // timeout == -1 означає "чекати безстроково", як і в драйвері.
        TickType_t msToTicks(int timeoutMs)
        {
            if (timeoutMs < 0)
            {
                return portMAX_DELAY;
            }
            if (timeoutMs == 0)
            {
                return 0;
            }
            // При CONFIG_FREERTOS_HZ=100 pdMS_TO_TICKS() округлює вниз до цілих тіків,
            // тому таймаут менший за один тік став би "не чекати взагалі".
            const TickType_t ticks = pdMS_TO_TICKS(timeoutMs);
            return (ticks == 0) ? 1 : ticks;
        }
    } // namespace

    void I2CHandler::init()
    {
        log_.i("Initialize I2C bus");

        i2c_master_bus_config_t bus_cfg = {};
        bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_cfg.i2c_port = i2cConfig::hostPort;
        bus_cfg.sda_io_num = i2cConfig::sdaPin;
        bus_cfg.scl_io_num = i2cConfig::sclPin;
        bus_cfg.glitch_ignore_cnt = 7;
        bus_cfg.flags.enable_internal_pullup = true;

        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &masterBus_));
        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr)
        {
            // Мьютекс шини обов'язковий: без нього всі I2C-операції мовчки
            // повертатимуть таймаут, тобто вся шина виглядатиме живою, але
            // не працюватиме.
            log_.e("Mutex has not been created!");
            abort();
        }
    }

    i2c_master_bus_handle_t I2CHandler::getMasterBus() const
    {
        return masterBus_;
    }

    esp_err_t I2CHandler::addDevice(const i2c_device_config_t *devConfig, i2c_master_dev_handle_t *devHandle)
    {
        esp_err_t ret = i2c_master_bus_add_device(masterBus_, devConfig, devHandle);
        if (ret != ESP_OK)
        {
            log_.e("Adding device to masterbus has been failed!");
        }
        return ret;
    }

    void I2CHandler::scan()
    {
        for (uint8_t addr = 0x03; addr < 0x78; addr++)
        {
            if (i2c_master_probe(masterBus_, addr, 50) == ESP_OK)
            {
                log_.i("Found device at 0x%02X", addr);
            }
        }
    }

    esp_err_t I2CHandler::transmit(i2c_master_dev_handle_t devHandle, const uint8_t *data, size_t size, int timeout)
    {
        if (!devHandle)
        {
            log_.e("devHandle has not been passed!");
            return ESP_FAIL;
        }
        if (!data)
        {
            log_.e("Data has not been passed!");
            return ESP_FAIL;
        }
        if (size == 0)
        {
            log_.e("Size must be > 0!");
            return ESP_FAIL;
        }
        mutex::MutexGuard lock(mutex_, msToTicks(timeout));
        if (lock.isLocked())
        {
            esp_err_t ret;
            ret = i2c_master_transmit(devHandle, data, size, timeout);
            if (ret != ESP_OK)
            {
                log_.e("Error while transmitting data: %s", esp_err_to_name(ret));
            }
            return ret;
        }

        log_.e("I2C Mutex timeout error.");
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t I2CHandler::transmitReceive(i2c_master_dev_handle_t devHandle, const uint8_t *sendData, size_t sendSize, uint8_t *receiveData, size_t receiveSize, int timeout)
    {
        if (!devHandle)
        {
            log_.e("devHandle has not been passed!");
            return ESP_FAIL;
        }
        if (!sendData)
        {
            log_.e("Send data has not been passed!");
            return ESP_FAIL;
        }
        if (sendSize == 0)
        {
            log_.e("Send size must be > 0!");
            return ESP_FAIL;
        }
        if (!receiveData)
        {
            log_.e("Receive data buffer has not been initialized!");
            return ESP_FAIL;
        }
        if (receiveSize == 0)
        {
            log_.e("Receive size must be > 0!");
            return ESP_FAIL;
        }
        mutex::MutexGuard lock(mutex_, msToTicks(timeout));
        if (lock.isLocked())
        {
            esp_err_t ret;
            ret = i2c_master_transmit_receive(devHandle, sendData, sendSize, receiveData, receiveSize, timeout);
            if (ret != ESP_OK)
            {
                log_.e("Error while transmitting/receiving data: %s", esp_err_to_name(ret));
                log_.i("sendSize: %d", sendSize);
                for (size_t i = 0; i < sendSize; ++i)
                {
                    log_.i("sendData[%d]: 0x%02" PRIX8, i, sendData[i]);
                }
            }
            return ret;
        }

        log_.e("I2C Mutex timeout error.");
        return ESP_ERR_TIMEOUT;
    }

    esp_err_t I2CHandler::receive(i2c_master_dev_handle_t devHandle, uint8_t *data, size_t size, int timeout)
    {
        if (!devHandle)
        {
            log_.e("devHandle has not been passed!");
            return ESP_FAIL;
        }
        if (!data)
        {
            log_.e("Receive data buffer has not been passed!");
            return ESP_FAIL;
        }
        if (size == 0)
        {
            log_.e("Size must be > 0!");
            return ESP_FAIL;
        }
        mutex::MutexGuard lock(mutex_, msToTicks(timeout));
        if (lock.isLocked())
        {
            esp_err_t ret;
            ret = i2c_master_receive(devHandle, data, size, timeout);
            if (ret != ESP_OK)
            {
                log_.e("Error while receiving data: %s", esp_err_to_name(ret));
            }
            return ret;
        }

        log_.e("I2C Mutex timeout error.");
        return ESP_ERR_TIMEOUT;
    }

    I2CDevice::I2CDevice(I2CHandler &bus, uint16_t address)
        : bus_{bus}, address_{address} {}

    bool I2CDevice::init()
    {
        i2c_device_config_t config = {};
        config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        config.device_address = address_;
        config.scl_speed_hz = i2cConfig::clockSpeedHz;

        return bus_.addDevice(&config, &handle_) == ESP_OK;
    }

    void I2CDevice::setTimeout(int timeout)
    {
        timeout_ = timeout;
    }

    esp_err_t I2CDevice::transmit(const uint8_t *data, size_t size)
    {
        return bus_.transmit(handle_, data, size, timeout_);
    }

    esp_err_t I2CDevice::transmitReceive(const uint8_t *sendData, size_t sendSize, uint8_t *receiveData, size_t receiveSize)
    {
        return bus_.transmitReceive(handle_, sendData, sendSize, receiveData, receiveSize, timeout_);
    }

    esp_err_t I2CDevice::receive(uint8_t *data, size_t size)
    {
        return bus_.receive(handle_, data, size, timeout_);
    }
}