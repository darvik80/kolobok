#include "FileIO.h"
#include <SDL2/SDL.h>

std::optional<std::string> readFile(std::string_view path) {
    SDL_RWops *rw = SDL_RWFromFile(std::string(path).c_str(), "rb");
    if (!rw) return std::nullopt;
    Sint64 size = SDL_RWsize(rw);
    std::string data(size > 0 ? size_t(size) : 0, '\0');
    size_t got = size > 0 ? SDL_RWread(rw, data.data(), 1, data.size()) : 0;
    SDL_RWclose(rw);
    if (got != data.size()) return std::nullopt;
    return data;
}

std::optional<nlohmann::json> readJson(std::string_view path) {
    auto text = readFile(path);
    if (!text) return std::nullopt;
    auto json = nlohmann::json::parse(*text, nullptr, false);
    if (json.is_discarded()) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Broken JSON %.*s", int(path.size()), path.data());
        return std::nullopt;
    }
    return json;
}
