#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

// Whole file through SDL_RWops: a plain file on desktop, a packed asset inside the APK on Android
std::optional<std::string> readFile(std::string_view path);

// nullopt when the file is missing or broken (the reason goes to the log)
std::optional<nlohmann::json> readJson(std::string_view path);
