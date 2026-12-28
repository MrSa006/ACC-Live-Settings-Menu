#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace ACCMenu {
bool ReadIniBytes(const std::filesystem::path& path, std::string& bytes);

// Updates the contents of the existing file, without replacing its directory
// entry. A verified, independent backup must exist before modifying the INI.
bool SaveIniInPlace(const std::filesystem::path& path, std::string_view before,
                    std::string_view after, std::string& error);
}
