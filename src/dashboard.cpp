#include "dashboard.hpp"
#include "config.hpp"
#include "symbols.hpp"

namespace dashboard
{
    namespace
    {
        // Зона, яку займає секція дати (день, місяць, рік).
        // Цифри дати та роздільники малюються з startY = 2 і мають висоту 8,
        // тобто займають рядки 2..9.
        constexpr uint8_t DATE_SECTION_X = 0;
        constexpr uint8_t DATE_SECTION_WIDTH = 55;
        constexpr uint8_t DATE_SECTION_Y = 2;
        constexpr uint8_t DATE_SECTION_HEIGHT = 8;

        // Зона meteo: три рядки по 16px кожен (температура, вологість, тиск).
        // Текст "no meteo data" займає по одному слову в кожному рядку.
        constexpr uint8_t METEO_SECTION_X = 9;
        constexpr uint8_t METEO_SECTION_Y = 16;
        constexpr uint8_t METEO_SECTION_HEIGHT = 16;
        constexpr uint8_t METEO_SECTION_WIDTH = 50;

        // Одиниці вимірювання (шрифт 6x8, висота 8px).
        // "mm" стоїть праворуч від значення тиску, "lux" - під значенням
        // освітленості, вирівнюванням по центру з ним.
        constexpr uint8_t UNIT_Y = 56;
        constexpr uint8_t PRESSURE_UNIT_X = 58;
        constexpr uint8_t LIGHT_UNIT_X = 100;

        // Секція світла: значення (y=48..56) та одиниця вимірювання (y=56..64).
        // Обидва рядки центруються на LIGHT_UNIT_X.
        constexpr uint8_t LIGHT_SECTION_X = 100;
        constexpr uint8_t LIGHT_SECTION_Y = 48;

        void createStaticGraphics(screen::ScreenHandler &handler)
        {
            using namespace symbols;

            // Метео: температура, вологість, тиск.
            handler.updateVirtualScreen(getSymbolRect(Symbol::TEMPERATURE_ICON), 1, 17);
            handler.updateVirtualScreen(getSymbolRect(Symbol::DEGREE), 60, 16);
            handler.updateVirtualScreen(getLetterRect(Letter::C), 65, 16);

            handler.updateVirtualScreen(getSymbolRect(Symbol::HUMIDITY_ICON), 0, 32);
            handler.updateVirtualScreen(getSymbolRect(Symbol::PERCENT), 63, 32);
            handler.updateVirtualScreen(getSymbolRect(Symbol::PRESSURE_ICON), 0, 48);

            // Світло: іконка, вертикальні лінії та горизонтальний відлік.
            handler.updateVirtualScreen(getSymbolRect(Symbol::LIGHTNESS_ICON), 95, 24);
            uint8_t vLineBuff[16];
            handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 48), 78, 16);
            handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 43), 120, 19);
            handler.updateVirtualScreen(getVLineRect(vLineBuff, 1, 43), 125, 19);
            uint8_t hLineBuff[10];
            for (uint8_t i = 0; i < 10; ++i)
            {
                hLineBuff[i] = 0b00100000;
            }
            symbols::Rect hLineRect = {
                .width = 10,
                .height = 8,
                .data = hLineBuff,
                .mask = hLineBuff,
            };
            handler.updateVirtualScreen(hLineRect, 118, 56);

            // Дата і час: роздільник та лінія під рядком.
            uint8_t dateTimeLineBuff[128];
            handler.updateVirtualScreen(symbols::getHLineRect(dateTimeLineBuff, 128, 1, 6), 0, 8);

            handler.updateVirtualScreen(getSymbolRect(Symbol::COLON, Size::SMALL), 89, 2);
            handler.updateVirtualScreen(getSymbolRect(Symbol::COLON, Size::SMALL), 109, 2);
        }

        // Роздільники дати: тире між днем, місяцем і роком.
        void createDateSeparators(screen::ScreenHandler &handler)
        {
            using namespace symbols;
            handler.updateVirtualScreen(getSymbolRect(Symbol::MINUS, Size::SMALL), 14, 2);
            handler.updateVirtualScreen(getSymbolRect(Symbol::MINUS, Size::SMALL), 34, 2);
        }
    } // namespace

    Handles init(screen::ScreenHandler &handler)
    {
        Handles handles{};

        createStaticGraphics(handler);

        screen::ValueFieldConfig valueConfig = {
            .startX = 55,
            .startY = 16,
            .showDecimals = true,
            .showSign = true,
            .decimalPlaces = meteoConfig::tempDecimalPlaces,
            .maxWidth = 0,
            .gapWidth = 1,
            .direction = screen::DirectionFromX::LEFT,
            .size = symbols::Size::LARGE,
        };
        handles.temp = handler.createValueField(valueConfig);

        valueConfig.startY = 32;
        valueConfig.showSign = false;
        handles.humid = handler.createValueField(valueConfig);

        valueConfig.startY = 48;
        valueConfig.showDecimals = false;
        handles.pres = handler.createValueField(valueConfig);

        // Текстові поля для індикації відсутності модуля meteo.
        // Кожне слово вирівнюється по вертикалі у своїй зоні 16px, щоб
        // слова стояли ближче один до одного.
        screen::TextFieldConfig meteoTextConfig = {
            .startX = METEO_SECTION_X,
            .startY = METEO_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = METEO_SECTION_HEIGHT,
            .zoneWidth = METEO_SECTION_WIDTH,
            .direction = screen::DirectionFromX::CENTER,
            .verticalAlign = screen::VerticalAlign::BOTTOM,
        };
        handles.noMeteo = handler.createTextField(meteoTextConfig);

        meteoTextConfig.startY = METEO_SECTION_Y + METEO_SECTION_HEIGHT;
        meteoTextConfig.verticalAlign = screen::VerticalAlign::CENTER;
        handles.meteoWord = handler.createTextField(meteoTextConfig);

        meteoTextConfig.startY = METEO_SECTION_Y + 2 * METEO_SECTION_HEIGHT;
        meteoTextConfig.verticalAlign = screen::VerticalAlign::TOP;
        handles.meteoData = handler.createTextField(meteoTextConfig);

        valueConfig.startX = 100;
        valueConfig.direction = screen::DirectionFromX::CENTER;
        valueConfig.size = symbols::Size::SMALL;
        handles.light = handler.createValueField(valueConfig);

        // Одиниці вимірювання: тиск та освітленість.
        screen::TextFieldConfig unitConfig = {
            .startX = PRESSURE_UNIT_X,
            .startY = UNIT_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = symbols::font::CHAR_HEIGHT,
            .zoneWidth = 0,
            .direction = screen::DirectionFromX::RIGHT,
            .verticalAlign = screen::VerticalAlign::TOP,
        };
        handles.pressureUnit = handler.createTextField(unitConfig);
        handler.updateTextField(handles.pressureUnit, "mm");

        unitConfig.startX = LIGHT_UNIT_X;
        unitConfig.direction = screen::DirectionFromX::CENTER;
        handles.lightUnit = handler.createTextField(unitConfig);
        handler.updateTextField(handles.lightUnit, "lux");

        // Текстові поля секції світла: "no" замість значення,
        // "data" замість одиниці вимірювання.
        screen::TextFieldConfig lightTextConfig = {
            .startX = LIGHT_SECTION_X,
            .startY = LIGHT_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            .zoneHeight = symbols::font::CHAR_HEIGHT,
            .zoneWidth = 0,
            .direction = screen::DirectionFromX::CENTER,
            .verticalAlign = screen::VerticalAlign::TOP,
        };
        handles.noLight = handler.createTextField(lightTextConfig);

        lightTextConfig.startY = LIGHT_SECTION_Y + symbols::font::CHAR_HEIGHT;
        handles.lightData = handler.createTextField(lightTextConfig);

        screen::ValueBarConfig barConfig = {
            .startX = 122,
            .startY = 61,
            .width = 2,
            .height = 43,
            .minValue = 0,
            .maxValue = 100000,
            .direction = screen::DirectionFromY::UP,
            .scale = screen::BarScale::LOGARITHMIC,
        };
        handles.lightBar = handler.createValueBar(barConfig);

        screen::ValueFieldConfig dateTimeValueConfig = {
            .startX = 0,
            .startY = 2,
            .showDecimals = false,
            .showSign = false,
            .decimalPlaces = 0,
            .intDigits = 2,
            .maxWidth = 0,
            .gapWidth = 1,
            .direction = screen::DirectionFromX::RIGHT,
            .size = symbols::Size::SMALL,
        };
        handles.day = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 20;
        handles.month = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 40;
        handles.year = handler.createValueField(dateTimeValueConfig);

        screen::TextFieldConfig noRtcConfig = {
            .startX = DATE_SECTION_X,
            .startY = DATE_SECTION_Y,
            .maxWidth = 0,
            .gapWidth = 1,
            // Текст починається з лівого краю зони дати, тому напрямок RIGHT.
            .direction = screen::DirectionFromX::RIGHT,
        };        handles.noRtc = handler.createTextField(noRtcConfig);

        dateTimeValueConfig.startX = 75;
        handles.hours = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 95;
        handles.minutes = handler.createValueField(dateTimeValueConfig);
        dateTimeValueConfig.startX = 115;
        handles.seconds = handler.createValueField(dateTimeValueConfig);

        return handles;
    }

    void updateDateSection(screen::ScreenHandler &handler, Handles &handles,
                           uint8_t day, uint8_t month, uint8_t year, bool rtcAvailable)
    {
        // Порядок важливий: спершу очищаємо зону, потім малюємо вміст.
        // Текстове поле "no rtc" очищає власну ширину, тому дата має бути
        // намальована після нього, а не до.
        if (!rtcAvailable)
        {
            // Стираємо всю дату разом з роздільниками і показуємо повідомлення.
            handler.clearRegion(DATE_SECTION_X, DATE_SECTION_Y, DATE_SECTION_WIDTH, DATE_SECTION_HEIGHT);
            handler.updateTextField(handles.noRtc, "no rtc");
            return;
        }

        // RTC знову доступний: прибираємо повідомлення і повертаємо дату.
        handler.updateTextField(handles.noRtc, "");
        createDateSeparators(handler);
        handler.updateValueField(handles.day, day, 0, true);
        handler.updateValueField(handles.month, month, 0, true);
        handler.updateValueField(handles.year, year, 0, true);
    }

    void updateMeteoSection(screen::ScreenHandler &handler, Handles &handles,
                            int32_t tempIntPart, uint16_t tempFracPart,
                            int32_t humidIntPart, uint16_t humidFracPart,
                            int32_t presIntPart, bool meteoAvailable)
    {
        if (!meteoAvailable)
        {
            // Очищаємо тільки намальовані значення, щоб не зачепити іконки
            // та одиниці вимірювання поруч.
            handler.clearValueField(handles.temp);
            handler.clearValueField(handles.humid);
            handler.clearValueField(handles.pres);
            handler.updateTextField(handles.noMeteo, "no");
            handler.updateTextField(handles.meteoWord, "meteo");
            handler.updateTextField(handles.meteoData, "data");
            return;
        }

        // Модуль знову доступний: прибираємо повідомлення та повертаємо значення.
        handler.updateTextField(handles.noMeteo, "");
        handler.updateTextField(handles.meteoWord, "");
        handler.updateTextField(handles.meteoData, "");
        handler.updateValueField(handles.temp, tempIntPart, tempFracPart, true);
        handler.updateValueField(handles.humid, humidIntPart, humidFracPart, true);
        handler.updateValueField(handles.pres, presIntPart, 0, true);
    }

    void updateLightSection(screen::ScreenHandler &handler, Handles &handles,
                            uint32_t lightValue, bool lightAvailable)
    {
        if (!lightAvailable)
        {
            // Очищаємо тільки намальоване значення, щоб не зачепити статичні
            // лінії бару поруч.
            handler.clearValueField(handles.light);
            handler.updateTextField(handles.noLight, "no");
            // "lux" і "data" займають той самий рядок, тому одиницю вимірювання
            // прибираємо першою - інакше її очищення з'їсть частину "data".
            handler.updateTextField(handles.lightUnit, "");
            handler.updateTextField(handles.lightData, "data");
            return;
        }

        // Модуль знову доступний: прибираємо повідомлення та повертаємо значення.
        handler.updateTextField(handles.noLight, "");
        // "data" та "lux" займають той самий рядок: спершу прибираємо "data",
        // інакше очищення "lux" з'їсть його залишки.
        handler.updateTextField(handles.lightData, "");
        handler.updateTextField(handles.lightUnit, "lux");
        handler.updateValueField(handles.light, static_cast<int32_t>(lightValue), 0, true);
    }
} // namespace dashboard
