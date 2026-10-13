#include "FileIO.h"
#include <SDL3/SDL.h>

std::optional<std::string> readFile(std::string_view path) {
    SDL_IOStream *io = SDL_IOFromFile(std::string(path).c_str(), "rb");
    if (!io) return std::nullopt;
    Sint64 size = SDL_GetIOSize(io);
    std::string data(size > 0 ? size_t(size) : 0, '\0');
    size_t got = size > 0 ? SDL_ReadIO(io, data.data(), data.size()) : 0;
    SDL_CloseIO(io);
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
