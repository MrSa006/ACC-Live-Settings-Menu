#include "Localization.h"
#include "IniModel.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace ACCMenu;
namespace fs=std::filesystem;
int main(int argc,char** argv){
    assert(argc==2);
    Catalog c;
    assert(ParseCatalog(R"({"text":"\u00fc\uD83D\uDE00","q":"a\"b"})",c));
    assert(c.at("text")=="ü😀"&&c.at("q")=="a\"b");
    assert(!ParseCatalog(R"({"a":"b","a":"c"})",c));
    assert(!ParseCatalog(R"({"x":"\uD800"})",c));
    assert(!ParseCatalog(R"({"a": 1})",c));
    assert(!ParseCatalog(R"({"a":"b",})",c));
    assert(!ParseCatalog("{\"x\":\"\xc0\x80\"}",c));
    const fs::path source=argv[1];
    const auto root=fs::temp_directory_path()/"accmenu_locale_test_210";
    assert(!fs::exists(root));
    struct Guard{fs::path p;~Guard(){std::error_code ec;fs::remove_all(p,ec);}} guard{root};
    fs::create_directories(root/"ACCMenu");
    fs::copy(source,root/"ACCMenu"/"Languages",fs::copy_options::recursive);
    Localization l;l.Load(root);
    assert(l.Languages().size()==8);
    assert(l.Translate("Save INI")=="Save INI");
    for(std::size_t i=0;i<l.Languages().size();++i){
        assert(l.Select(i));
        const auto& catalog=l.Languages()[i].text;
        for(auto& f:Fields)assert(catalog.contains(f.label)&&!catalog.at(f.label).empty());
        assert(catalog.contains("Language")&&catalog.contains("Save INI"));
    }
    std::size_t turkish=0;
    for(std::size_t i=0;i<l.Languages().size();++i)if(l.Languages()[i].id=="Turkish")turkish=i;
    assert(turkish&&l.Select(turkish));
    assert(l.Translate("Save INI")=="INI kaydet");
    assert(l.Translate("Unknown technical message")=="Unknown technical message");
    assert(l.Translate("Cannot save: Force first person and force third person cannot both be enabled.")=="Kaydedilemiyor: Zorunlu birinci ve üçüncü şahıs aynı anda açılamaz.");
    Localization again;again.Load(root);assert(again.Languages()[again.Selected()].id=="Turkish");
    {std::ofstream f(root/"ACCMenu"/"Languages"/"Custom.json");f<<R"({"_language_name":"Custom","Save INI":"Example"})";}
    {std::ofstream f(root/"ACCMenu"/"Languages"/"Broken.json");f<<"{";}
    again.Load(root);assert(again.Languages().size()==9);
    std::size_t custom=0;
    for(std::size_t i=0;i<again.Languages().size();++i)if(again.Languages()[i].id=="Custom")custom=i;
    assert(custom&&again.Select(custom));assert(again.Translate("Save INI")=="Example");assert(again.Translate("Unsaved changes")=="Unsaved changes");
    {std::ofstream f(root/"ACCMenu.ini");f<<"Language=../invalid\n";}
    again.Load(root);assert(again.Selected()==0);
    again.Load(root/"missing");assert(again.Languages().size()==1&&again.Translate("Save INI")=="Save INI");
    std::cout<<"PASS: 8 catalogs, UTF-8 / Unicode escapes, field coverage, saved language, added custom locale, malformed file and missing-key fallback.\n";
}
