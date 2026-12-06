#pragma once

#include "screen.hpp"

namespace dashboard
{
    // Хендли полів і барів панелі. Використовуються для оновлення показників.
    struct Handles
    {
        screen::ValueHandle temp;
        screen::ValueHandle humid;
        screen::ValueHandle pres;
        screen::ValueHandle light;
        screen::ValueHandle lightBar;
        screen::ValueHandle day;
        screen::ValueHandle month;
        screen::ValueHandle year;
        screen::ValueHandle hours;
        screen::ValueHandle minutes;
        screen::ValueHandle seconds;
        screen::ValueHandle noRtc;
    };

    // Малює статичну графіку панелі та створює поля для всіх показників.
    // Повертає хендли створених полів і барів.
    Handles init(screen::ScreenHandler &handler);

    // Оновлює секцію дати. Якщо rtcAvailable == false, замість дати
    // показується повідомлення про відсутність модуля RTC.
    void updateDateSection(screen::ScreenHandler &handler, Handles &handles,
                           uint8_t day, uint8_t month, uint8_t year, bool rtcAvailable);
} // namespace dashboard
