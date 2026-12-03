#pragma once

#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"

namespace i2c
{
    class I2CHandler
    {
    public:
        void init();
        i2c_master_bus_handle_t getMasterBus() const;
        void scan();
        esp_err_t transmit(i2c_master_dev_handle_t devHandle, const uint8_t *data, size_t size, int timeout = -1);
        esp_err_t transmitReceive(i2c_master_dev_handle_t devHandle, const uint8_t *sendData, size_t sendSize, uint8_t *receiveData, size_t receiveSize, int timeout = -1);

    private:
        i2c_master_bus_handle_t masterBus_;
        SemaphoreHandle_t mutex_ = nullptr;
    };
} // namespace i2c