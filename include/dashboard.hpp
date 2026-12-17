#pragma once

#include "screen.hpp"
#include "logger.hpp"
#include "config.hpp"
#include <algorithm>
#include <time.h>

namespace dashboard
{
    namespace layout
    {
        namespace general
        {
            constexpr uint8_t H_LINE_Y = 12;
            constexpr uint8_t LINE_THICKNESS = 1;
            constexpr uint8_t V_LINE_X = 83;
            constexpr uint8_t V_LINE_START_Y = H_LINE_Y + 1;
            constexpr uint8_t V_LINE_HEIGHT = lcdConfig::vRes - H_LINE_Y - 1;
        }

        namespace meteo
        {
            constexpr uint8_t LINE_HEIGHT = 16;
            constexpr uint8_t LINE1_Y = 16;
            constexpr uint8_t LINE2_Y = 32;
            constexpr uint8_t LINE3_Y = 48;
            constexpr uint8_t UNITS_X = 61;
            constexpr uint8_t MAX_UNITS_WIDTH = 17; // 2 symbols 8x16 + GAP 1px
            constexpr uint8_t TEMP_ICON_X = 2;
            constexpr uint8_t HUMID_ICON_X = 0;
            constexpr uint8_t PRESS_ICON_X = 0;
            constexpr uint8_t GAP = 3;
            constexpr uint8_t VALUE_RIGHT_X = UNITS_X - GAP;
            constexpr uint8_t MAX_ICON_WIDTH = std::max({symbols::symbol::temperatureIconRect.width,
                                                         symbols::symbol::humidityIconRect.width,
                                                         symbols::symbol::pressureIconRect.width});
            constexpr uint8_t MAX_VALUE_WIDTH = VALUE_RIGHT_X - MAX_ICON_WIDTH - GAP;
            constexpr uint8_t MAX_VALUE_CHARS = 10;
            constexpr uint8_t WORD_CENTER_X = VALUE_RIGHT_X - (MAX_VALUE_WIDTH / 2);
            constexpr uint8_t WORD_MAX_WIDTH = MAX_VALUE_WIDTH + 2; // трохи налазимо на GAPS, щоб компенсувати похибку при центруванні
            constexpr uint8_t MAX_WORD_CHARS = 6;
        }

        namespace light
        {
            constexpr uint8_t LINE_HEIGHT = 8;
            constexpr uint8_t LINE1_Y = 48;
            constexpr uint8_t LINE2_Y = 56;
            constexpr uint8_t BAR_WIDTH = 5;
            constexpr uint8_t BAR_X = lcdConfig::hRes - BAR_WIDTH - 1; // 121
            constexpr uint8_t BAR_Y = general::H_LINE_Y + 4;
            constexpr uint8_t BAR_HEIGHT = lcdConfig::vRes - BAR_Y;
            constexpr uint8_t BAR_MIN_VALUE = 0;
            constexpr uint32_t BAR_MAX_VALUE = 100000;
            constexpr uint8_t GAP = 1;
            constexpr uint8_t TEXT_WIDTH = BAR_X - general::V_LINE_X - 1 - 2 * GAP;
            constexpr uint8_t TEXT_CENTER_X = general::V_LINE_X + 1 + (TEXT_WIDTH / 2);
            constexpr uint8_t ICON_X = TEXT_CENTER_X - symbols::symbol::lightnessIconRect.width / 2;
            constexpr uint8_t ICON_Y = general::H_LINE_Y + 4;
            constexpr uint8_t MAX_VALUE_CHARS = 6;
            constexpr uint8_t MAX_WORD_CHARS = 4;
        }

        namespace datetime
        {
            constexpr uint8_t LINE_HEIGHT = 8;
            constexpr uint8_t LINE_Y = 2;
            constexpr uint8_t DATE_X = 0;
            constexpr uint8_t DATE_CHARS = 8;
            constexpr uint8_t DATE_WIDTH = 55; // 8 chars x 6px + 7 gaps x 1px;
            constexpr uint8_t TIME_X = lcdConfig::hRes - 1;
            constexpr uint8_t TIME_CHARS = 8;
            constexpr uint8_t TIME_WIDTH = 55; // 8 chars x 6px + 7 gaps x 1px;
            constexpr uint8_t MAX_WORD_CHARS = 6;
        }
    }

    struct Text
    {
        const char *text;
        uint8_t length;

        template <size_t N>
        constexpr Text(const char (&str)[N]) : text(str), length(N - 1) {}
    };

    namespace units
    {
        constexpr uint8_t MAX_UNIT_CHARS = 4;

        constexpr char CELSIUS_TEXT[] = {bitmaps::CHAR_DEGREE, 'C', '\0'};
        constexpr Text CELSIUS{CELSIUS_TEXT};
        constexpr Text PERCENT{"%"};
        constexpr Text MM{"mm"};
        constexpr Text LUX{"lux"};
    }

    namespace text
    {
        constexpr Text NO{"no"};
        constexpr Text METEO{"meteo"};
        constexpr Text DATA{"data"};
        constexpr Text NO_RTC("no rtc");
    }

    struct MeteoData
    {
        int32_t temperature; // scaled
        uint32_t humidity;   // scaled
        uint32_t pressure;   // scaled
    };

    class MeteoSection
    {
    public:
        explicit MeteoSection(screen::ScreenHandler &screen);

        void renderStaticIcons() const;
        void renderStaticUnits() const;
        void renderStatic() const;
        void renderNoSensor() const;
        void update(const MeteoData &data) const;

    private:
        screen::ScreenHandler &screen_;
        field::Field tempField_;
        field::Field humidField_;
        field::Field pressField_;

        void drawIcon(symbols::Symbol symbol, uint8_t x, uint8_t y) const;
        void drawUnit(const Text &unit, uint8_t y) const;
        void drawWord(const Text &word, uint8_t y, screen::VerticalAlign valign) const;
        void updateValue(const field::Field &field, int32_t value, uint8_t decimals, bool showPlus) const;
    }; // class MeteoSection

    class LightSection
    {
    public:
        explicit LightSection(screen::ScreenHandler &screen);

        void renderStaticIcons() const;
        void renderStaticUnits() const;
        void renderStatic() const;
        void renderNoSensor();
        void update(uint32_t value);

    private:
        screen::ScreenHandler &screen_;
        field::Field lightField_;
        bar::Bar lightBar_;
        bool hasData_ = false;

        void drawWord(const Text &word, uint8_t y) const;
    }; // class LightSection

    class DateTimeSection
    {
    public:
        explicit DateTimeSection(screen::ScreenHandler &screen);
        void renderNoSensor();
        void updateDate(const tm &timeinfo);
        void updateTime(const tm &timeinfo) const;

    private:
        screen::ScreenHandler &screen_;
        field::Field dateField_;
        field::Field timeField_;

        bool hasData_ = true;
    }; // class DateTimeSection

    class SectionHandles
    {
    public:
        explicit SectionHandles(screen::ScreenHandler &handler);
        MeteoSection meteoSection;
        LightSection lightSection;
        DateTimeSection dateTimeSection;
        void renderLines();
        void init();

    private:
        screen::ScreenHandler &screen_;
    }; // class SectionHandles

} // namespace dashboard
