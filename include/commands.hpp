#pragma once

#include "console.hpp"
#include "meteo.hpp"
#include "light.hpp"
#include "rtc.hpp"
#include "screen.hpp"

namespace commands
{
    struct Dependencies
    {
        meteo::MeteoHandler *meteo;
        light::LightHandler *light;
        rtc::RTCHandler *rtc;
        screen::ScreenHandler *screen;
        console::ConsoleHandler *console;
    };

    void init(const Dependencies &deps);
    void onUserCommand(console::Command cmd);
    void onUserInput(const char *line);
}