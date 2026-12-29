#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ACCMenu {
using Catalog = std::map<std::string, std::string, std::less<>>;
// A locale is a flat UTF-8 JSON object of English keys and translated strings.
bool ParseCatalog(std::string_view bytes, Catalog& result);
struct Language {
    std::string id, name;
    Catalog text;
};
class Localization {
public:
    void Load(const std::filesystem::path& plugins);
    bool Select(std::size_t index);
    std::string Translate(std::string_view english) const;
    const std::vector<Language>& Languages() const { return languages_; }
    std::size_t Selected() const { return selected_; }
private:
    std::vector<Language> languages_{{"English","English",{}}};
    std::size_t selected_=0;
    std::filesystem::path config_;
};
}
