#pragma once

#include <initializer_list>
#include <string>
#include <string_view>

// The game speaks Russian; English texts come from assets/lang/en.json, keyed by the Russian ones
// (tools/lang.py collects them)
namespace lang {
    // the saved choice, else the system language: Russian for ru/uk/be and an unknown locale, English otherwise
    void init(std::string_view forced = {});
    bool english();
    void toggle();
    // "RU" / "EN"
    const char *code();

    // the text in the current language; a text without a translation stays Russian
    std::string tr(std::string_view ru);
    // "{}" in the pattern replaced by the arguments in turn
    std::string format(std::string_view pattern, std::initializer_list<std::string> args);
}

using lang::tr;
