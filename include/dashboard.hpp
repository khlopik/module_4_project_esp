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
    };

    // Малює статичну графіку панелі та створює поля для всіх показників.
    // Повертає хендли створених полів і барів.
    Handles init(screen::ScreenHandler &handler);
} // namespace dashboard
