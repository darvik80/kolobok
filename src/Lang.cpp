#include "Lang.h"
#include "FileIO.h"
#include <SDL3/SDL.h>
#include <set>
#include <unordered_map>

namespace {
    bool g_english = false;
    std::unordered_map<std::string, std::string> g_en;
    std::set<std::string> g_reported;

    std::string settingsPath() {
        char *dir = SDL_GetPrefPath("Kolobok", "Kolobok");
        if (!dir) {
            return {};
        }
        std::string path = std::string(dir) + "settings.json";
        SDL_free(dir);
        return path;
    }

    void save() {
        auto path = settingsPath();
        if (path.empty()) {
            return;
        }
        nlohmann::json j;
        if (auto old = readJson(path)) {
            j = *old;
        }
        j["lang"] = g_english ? "en" : "ru";
        auto text = j.dump();
        if (SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "wb")) {
            SDL_WriteIO(io, text.data(), text.size());
            SDL_CloseIO(io);
        }
    }

    bool systemEnglish() {
        int count = 0;
        SDL_Locale **locales = SDL_GetPreferredLocales(&count);
        if (!locales || count == 0) {
            return false;
        }
        std::string language = locales[0] && locales[0]->language ? locales[0]->language : "";
        SDL_free(locales);
        // "C" and the like say nothing about the player
        bool known = language.size() == 2;
        return known && language != "ru" && language != "uk" && language != "be";
    }
}

namespace lang {
    void init(std::string_view forced) {
        if (auto json = readJson("assets/lang/en.json")) {
            for (auto &[ru, en]: json->items()) {
                if (en.is_string() && !en.get<std::string>().empty()) {
                    g_en[ru] = en.get<std::string>();
                }
            }
        }
        if (!forced.empty()) {
            g_english = forced == "en";
            return;
        }
        auto path = settingsPath();
        if (!path.empty()) {
            if (SDL_IOStream *io = SDL_IOFromFile(path.c_str(), "rb")) {
                SDL_CloseIO(io);
                if (auto json = readJson(path)) {
                    g_english = json->value("lang", "ru") == "en";
                    return;
                }
            }
        }
        g_english = systemEnglish();
    }

    bool english() {
        return g_english;
    }

    void toggle() {
        g_english = !g_english;
        save();
    }

    const char *code() {
        return g_english ? "EN" : "RU";
    }

    std::string tr(std::string_view ru) {
        if (!g_english || ru.empty()) {
            return std::string(ru);
        }
        auto it = g_en.find(std::string(ru));
        if (it != g_en.end()) {
            return it->second;
        }
        // a text put together from translated parts has no Russian letters left and is fine as it is
        bool russian = std::string_view(ru).find("\xD0") != std::string_view::npos ||
                       std::string_view(ru).find("\xD1") != std::string_view::npos;
        if (russian && g_reported.insert(std::string(ru)).second) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No English for \"%.*s\", see tools/lang.py", int(ru.size()),
                        ru.data());
        }
        return std::string(ru);
    }

    std::string format(std::string_view pattern, std::initializer_list<std::string> args) {
        std::string out;
        auto arg = args.begin();
        for (size_t i = 0; i < pattern.size(); ++i) {
            if (pattern[i] == '{' && i + 1 < pattern.size() && pattern[i + 1] == '}' && arg != args.end()) {
                out += *arg++;
                ++i;
            } else {
                out += pattern[i];
            }
        }
        return out;
    }
}
