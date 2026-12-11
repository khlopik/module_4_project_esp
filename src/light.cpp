#include "light.hpp"
#include "config.hpp"

namespace light
{
    LightHandler::LightHandler(i2c::I2CHandler &bus)
        : device_{bus, lightConfig::i2cAddress} {}

    void LightHandler::init()
    {
        if (!device_.init())
        {
            abort();
        }

        if (initializeSensor())
        {
            status_ = i2c::Status::CONNECTED;
            // Читаємо перше вимірювання теж синхронно: інакше до першого
            // проходу задачі на екрані було б нульове значення.
            readValue();
        }

        // Задача створюється завжди, навіть якщо модуль зараз не підключено:
        // вона періодично намагається ініціалізувати датчик, щоб модуль можна
        // було підключити без перезавантаження пристрою.
        if (xTaskCreate(updateValueTask, "Update Light Value", 2048, this, 3, NULL) != pdTRUE)
        {
            log_.e("Failed to create update value task!");
            abort();
        }
    }

    bool LightHandler::sendCommand(uint8_t cmd)
    {
        esp_err_t ret = device_.transmit(&cmd, 1);
        if (ret != ESP_OK)
        {
            log_.e("Sending command has been failed!");
            return false;
        }
        return true;
    }

    bool LightHandler::initializeSensor()
    {
        // Вмикаємо датчик та запускаємо безперервне вимірювання.
        if (!sendCommand(light::cmd::POWER_ON))
        {
            return false;
        }
        if (!sendCommand(light::cmd::CONTINUOUS_HIGH_RES_MODE))
        {
            return false;
        }

        // Чекаємо на перше вимірювання. Затримка потрібна лише після
        // успішного вмикання датчика, тому при невдалих спробах ми
        // повертаємось вище і не чекаємо.
        vTaskDelay(pdMS_TO_TICKS(200));
        return true;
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
        log_.i("== updateValueLoop ==");
        bool initialized = status_ == i2c::Status::CONNECTED;
        log_.i("initialized: %s", initialized ? "TRUE" : "FALSE");
        log_.i("status_: %d", status_);

        while (true)
        {
            if (!initialized)
            {
                // Датчик ще не налаштовано: намагаємось зробити це, поки
                // модуль не з'явиться на шині.
                initialized = initializeSensor();
                if (!initialized)
                {
                    status_ = i2c::Status::DISCONNECTED;
                    vTaskDelay(pdMS_TO_TICKS(INIT_RETRY_INTERVAL_MS));
                    continue;
                }
                log_.i("Light sensor module has been initialized");
            }

            if (!readValue())
            {
                // Модуль відпав - скидаємо прапорець ініціалізації, щоб
                // при його поверненні ми знову перезапустили вимірювання.
                initialized = false;
                vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
                continue;
            }

            vTaskDelay(pdMS_TO_TICKS(lightConfig::refreshIntervalMs));
        }
    }

    bool LightHandler::readValue()
    {
        uint8_t data[2] = {0};
        if (device_.receive(data, sizeof(data)) != ESP_OK)
        {
            log_.e("Failed to send read request!");
            ++errorCount_;
            if (errorCount_ >= MAX_ERROR_COUNT && status_ != i2c::Status::DISCONNECTED)
            {
                status_ = i2c::Status::DISCONNECTED;
                log_.e("Light sensor module is not responding");
            }
            return false;
        }

        errorCount_ = 0;
        if (status_ != i2c::Status::CONNECTED)
        {
            status_ = i2c::Status::CONNECTED;
            log_.i("Light sensor module has been connected");
        }

        log_.i("Received data: 0x%02X 0x%02X", data[0], data[1]);
        uint32_t rawValue = (static_cast<uint32_t>(data[0]) << 8) | static_cast<uint32_t>(data[1]);
        value_ = static_cast<uint32_t>(rawValue / 1.2); // Convert raw value to lux
        log_.i("Light value: %u", value_);

        return true;
    }

    uint32_t LightHandler::getValue() const
    {
        return value_;
    }

    i2c::Status LightHandler::getStatus() const
    {
        return status_;
    }
}