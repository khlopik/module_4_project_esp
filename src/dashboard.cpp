#include "dashboard.hpp"
#include "config.hpp"
#include "symbols.hpp"

namespace dashboard
{
    MeteoSection::MeteoSection(screen::ScreenHandler &screen)
        : screen_(screen),
          tempField_(screen, layout::meteo::VALUE_RIGHT_X, layout::meteo::LINE1_Y, layout::meteo::MAX_VALUE_WIDTH, layout::meteo::LINE_HEIGHT, screen::DirectionFromX::LEFT, screen::VerticalAlign::CENTER),
          humidField_(screen, layout::meteo::VALUE_RIGHT_X, layout::meteo::LINE2_Y, layout::meteo::MAX_VALUE_WIDTH, layout::meteo::LINE_HEIGHT, screen::DirectionFromX::LEFT, screen::VerticalAlign::CENTER),
          pressField_(screen, layout::meteo::VALUE_RIGHT_X, layout::meteo::LINE3_Y, layout::meteo::MAX_VALUE_WIDTH, layout::meteo::LINE_HEIGHT, screen::DirectionFromX::LEFT, screen::VerticalAlign::CENTER)
    {
    }

    void MeteoSection::renderStaticIcons() const
    {
        drawIcon(symbols::Symbol::TEMPERATURE_ICON, layout::meteo::TEMP_ICON_X, layout::meteo::LINE1_Y);
        drawIcon(symbols::Symbol::HUMIDITY_ICON, layout::meteo::HUMID_ICON_X, layout::meteo::LINE2_Y);
        drawIcon(symbols::Symbol::PRESSURE_ICON, layout::meteo::PRESS_ICON_X, layout::meteo::LINE3_Y);
    }

    void MeteoSection::renderStaticUnits() const
    {
        drawUnit(units::CELSIUS, layout::meteo::LINE1_Y);
        drawUnit(units::PERCENT, layout::meteo::LINE2_Y);
        drawUnit(units::MM, layout::meteo::LINE3_Y);
    }

    void MeteoSection::renderStatic() const
    {
        renderStaticIcons();
        renderStaticUnits();
    }

    void MeteoSection::renderNoSensor() const
    {
        drawWord(text::NO, layout::meteo::LINE1_Y, screen::VerticalAlign::BOTTOM);
        drawWord(text::METEO, layout::meteo::LINE2_Y, screen::VerticalAlign::CENTER);
        drawWord(text::DATA, layout::meteo::LINE3_Y, screen::VerticalAlign::TOP);
    }

    void MeteoSection::update(const MeteoData &data) const
    {
        updateValue(tempField_, data.temperature, meteoConfig::tempDecimalPlaces, true);
        updateValue(humidField_, static_cast<int32_t>(data.humidity), meteoConfig::humidDecimalPlaces, false);
        updateValue(pressField_, static_cast<int32_t>(data.pressure), meteoConfig::pressureDecimalPlaces, false);
    }

    void MeteoSection::drawIcon(symbols::Symbol symbol, uint8_t x, uint8_t y) const
    {
        const symbols::Rect rect = getSymbolRect(symbol);
        if (rect.width)
        {
            screen_.updateVirtualScreen(rect, x, y);
        }
    }

    void MeteoSection::drawUnit(const Text &unit, uint8_t y) const
    {
        field::Field field{screen_, layout::meteo::UNITS_X, y, layout::meteo::MAX_UNITS_WIDTH, layout::meteo::LINE_HEIGHT, screen::DirectionFromX::RIGHT};
        symbols::Rect chars[units::MAX_UNIT_CHARS];
        const size_t count = field::buildText(unit.text, chars, units::MAX_UNIT_CHARS, symbols::Size::LARGE);
        field.draw(chars, count);
    }

    void MeteoSection::drawWord(const Text &word, uint8_t y, screen::VerticalAlign valign) const
    {
        field::Field field{screen_, layout::meteo::WORD_CENTER_X, y, layout::meteo::WORD_MAX_WIDTH, layout::meteo::LINE_HEIGHT, screen::DirectionFromX::CENTER, valign};
        symbols::Rect chars[layout::meteo::MAX_WORD_CHARS];
        const size_t count = field::buildText(word.text, chars, layout::meteo::MAX_WORD_CHARS, symbols::Size::SMALL);
        field.draw(chars, count);
    }

    void MeteoSection::updateValue(const field::Field &field, int32_t value, uint8_t decimals, bool showPlus) const
    {
        char text[layout::meteo::MAX_VALUE_CHARS + 1];
        helpers::formatScaled(value, decimals, text, sizeof(text), showPlus);
        symbols::Rect items[layout::meteo::MAX_VALUE_CHARS];

        size_t count = field::buildText(text, items, layout::meteo::MAX_VALUE_CHARS, symbols::Size::LARGE);
        field.draw(items, count);
    }

    LightSection::LightSection(screen::ScreenHandler &screen)
        : screen_(screen),
          lightField_(screen, layout::light::TEXT_CENTER_X, layout::light::LINE1_Y, layout::light::TEXT_WIDTH, layout::light::LINE_HEIGHT, screen::DirectionFromX::CENTER),
          lightBar_(screen, layout::light::BAR_X, layout::light::BAR_Y, layout::light::BAR_WIDTH, layout::light::BAR_HEIGHT, layout::light::BAR_MIN_VALUE, layout::light::BAR_MAX_VALUE, bar::BarDirection::UP, bar::BarScale::LOGARITHMIC)
    {
    }

    void LightSection::renderStaticUnits() const
    {
        field::Field field{screen_, layout::light::TEXT_CENTER_X, layout::light::LINE2_Y, layout::light::TEXT_WIDTH, layout::light::LINE_HEIGHT, screen::DirectionFromX::CENTER};
        symbols::Rect chars[units::MAX_UNIT_CHARS];
        const size_t count = field::buildText(units::LUX.text, chars, units::MAX_UNIT_CHARS, symbols::Size::SMALL);
        field.draw(chars, count);
    }

    void LightSection::renderStaticIcons() const
    {
        const symbols::Rect rect = symbols::getSymbolRect(symbols::Symbol::LIGHTNESS_ICON);
        if (rect.width)
        {
            screen_.updateVirtualScreen(rect, layout::light::ICON_X, layout::light::ICON_Y);
        }
    }

    void LightSection::renderStatic() const
    {
        renderStaticIcons();
        renderStaticUnits();
        lightBar_.drawFrame();
    }

    void LightSection::renderNoSensor()
    {
        hasData_ = false;
        drawWord(text::NO, layout::light::LINE1_Y);
        drawWord(text::DATA, layout::light::LINE2_Y);
    }

    void LightSection::update(uint32_t value)
    {
        if (!hasData_)
        {
            renderStaticUnits();
            hasData_ = true;
        }
        char text[layout::light::MAX_VALUE_CHARS + 1];
        helpers::formatScaled(value, lightConfig::lightDecimalPlaces, text, sizeof(text), false);
        symbols::Rect items[layout::light::MAX_VALUE_CHARS];

        size_t count = field::buildText(text, items, layout::light::MAX_VALUE_CHARS, symbols::Size::SMALL);
        lightField_.draw(items, count);
        lightBar_.update(value);
    }

    void LightSection::drawWord(const Text &word, uint8_t y) const
    {
        field::Field field{screen_, layout::light::TEXT_CENTER_X, y, layout::light::TEXT_WIDTH, layout::light::LINE_HEIGHT, screen::DirectionFromX::CENTER};
        symbols::Rect chars[layout::light::MAX_WORD_CHARS];
        const size_t count = field::buildText(word.text, chars, layout::light::MAX_WORD_CHARS, symbols::Size::SMALL);
        field.draw(chars, count);
    }

    DateTimeSection::DateTimeSection(screen::ScreenHandler &screen)
        : screen_(screen),
          dateField_(screen, layout::datetime::DATE_X, layout::datetime::LINE_Y, layout::datetime::DATE_WIDTH, layout::datetime::LINE_HEIGHT),
          timeField_(screen, layout::datetime::TIME_X, layout::datetime::LINE_Y, layout::datetime::TIME_WIDTH, layout::datetime::LINE_HEIGHT, screen::DirectionFromX::LEFT)
    {
    }

    void DateTimeSection::renderNoSensor()
    {
        if (!hasData_)
        {
            return;
        }

        symbols::Rect chars[layout::datetime::MAX_WORD_CHARS + 1];
        const size_t count = field::buildText(text::NO_RTC.text, chars, layout::datetime::MAX_WORD_CHARS, symbols::Size::SMALL);
        dateField_.draw(chars, count);
        hasData_ = false;
    }

    void DateTimeSection::updateDate(const tm &timeInfo)
    {
        hasData_ = true;
        char buf[40];
        snprintf(buf,
                 sizeof(buf),
                 "%02u-%02u-%02u",
                 static_cast<unsigned>(timeInfo.tm_mday),
                 static_cast<unsigned>(timeInfo.tm_mon + 1),
                 static_cast<unsigned>(timeInfo.tm_year > 100 ? timeInfo.tm_year - 100 : 0)); // tm_year since 1900
        symbols::Rect dateChars[layout::datetime::DATE_CHARS + 1];
        const size_t count = field::buildText(buf, dateChars, layout::datetime::DATE_CHARS, symbols::Size::SMALL);
        dateField_.draw(dateChars, count);
    }

    void DateTimeSection::updateTime(const tm &timeInfo) const
    {
        char buf[40];
        snprintf(buf,
                 sizeof(buf),
                 "%02u:%02u:%02u",
                 static_cast<unsigned>(timeInfo.tm_hour),
                 static_cast<unsigned>(timeInfo.tm_min),
                 static_cast<unsigned>(timeInfo.tm_sec));
        symbols::Rect timeChars[layout::datetime::TIME_CHARS + 1];
        const size_t count = field::buildText(buf, timeChars, layout::datetime::TIME_CHARS, symbols::Size::SMALL);
        timeField_.draw(timeChars, count);
    }

    SectionHandles::SectionHandles(screen::ScreenHandler &handler)
        : meteoSection(handler), lightSection(handler), dateTimeSection(handler), screen_(handler) {}

    void SectionHandles::renderLines()
    {
        screen_.fillRegion(0, layout::general::H_LINE_Y, lcdConfig::hRes, layout::general::LINE_THICKNESS);
        screen_.fillRegion(layout::general::V_LINE_X, layout::general::V_LINE_START_Y, layout::general::LINE_THICKNESS, layout::general::V_LINE_HEIGHT);
    }
    void SectionHandles::init()
    {
        renderLines();
        meteoSection.renderStatic();
        lightSection.renderStatic();
    }
} // namespace dashboard
