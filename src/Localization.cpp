#include "Localization.h"
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <system_error>

namespace ACCMenu {
namespace {
namespace fs=std::filesystem;
constexpr std::size_t maxBytes=256*1024;
bool Utf8(std::string_view s){
    for(std::size_t i=0;i<s.size();){
        auto c=static_cast<unsigned char>(s[i++]);
        if(c<0x80){if(!c)return false;continue;}
        unsigned n=0;std::uint32_t cp=0,min=0;
        if(c>=0xC2&&c<=0xDF){n=1;cp=c&31;min=0x80;}
        else if(c>=0xE0&&c<=0xEF){n=2;cp=c&15;min=0x800;}
        else if(c>=0xF0&&c<=0xF4){n=3;cp=c&7;min=0x10000;}
        else return false;
        if(n>s.size()-i)return false;
        while(n--){c=static_cast<unsigned char>(s[i++]);if((c&0xC0)!=0x80)return false;cp=(cp<<6)|(c&63);}
        if(cp<min||cp>0x10FFFF||(cp>=0xD800&&cp<=0xDFFF))return false;
    }
    return true;
}
void AppendUtf8(std::string& out,std::uint32_t c){
    if(c<128)out+=static_cast<char>(c);
    else if(c<0x800){out+=static_cast<char>(0xC0|(c>>6));out+=static_cast<char>(0x80|(c&63));}
    else if(c<0x10000){out+=static_cast<char>(0xE0|(c>>12));out+=static_cast<char>(0x80|((c>>6)&63));out+=static_cast<char>(0x80|(c&63));}
    else{out+=static_cast<char>(0xF0|(c>>18));out+=static_cast<char>(0x80|((c>>12)&63));out+=static_cast<char>(0x80|((c>>6)&63));out+=static_cast<char>(0x80|(c&63));}
}
class Reader {
    std::string_view s;
    std::size_t pos=0;
    void Space(){while(pos<s.size()&&(s[pos]==' '||s[pos]=='\t'||s[pos]=='\r'||s[pos]=='\n'))++pos;}
    bool Take(char c){Space();if(pos==s.size()||s[pos]!=c)return false;++pos;return true;}
    bool Hex(std::uint32_t& v){
        v=0;
        for(int j=0;j<4;++j){if(pos==s.size())return false;char c=s[pos++];int d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(d<0)return false;v=(v<<4)|static_cast<unsigned>(d);}
        return true;
    }
    bool String(std::string& out){
        if(!Take('"'))return false;
        while(pos<s.size()){
            auto c=static_cast<unsigned char>(s[pos++]);
            if(c=='"')return Utf8(out);
            if(c<32)return false;
            if(c!='\\'){out+=static_cast<char>(c);continue;}
            if(pos==s.size())return false;
            switch(char e=s[pos++]){
            case '"':case '\\':case '/':out+=e;break;
            case 'b':out+='\b';break;case 'f':out+='\f';break;
            case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
            case 'u':{
                std::uint32_t v;if(!Hex(v)||v==0)return false;
                if(v>=0xD800&&v<=0xDBFF){if(s.substr(pos,2)!="\\u")return false;pos+=2;std::uint32_t low;if(!Hex(low)||low<0xDC00||low>0xDFFF)return false;v=0x10000+((v-0xD800)<<10)+(low-0xDC00);}
                else if(v>=0xDC00&&v<=0xDFFF)return false;
                AppendUtf8(out,v);break;
            }
            default:return false;
            }
        }
        return false;
    }
public:
    explicit Reader(std::string_view x):s(x){if(s.starts_with("\xEF\xBB\xBF"))pos=3;}
    bool Object(Catalog& out){
        Catalog next;
        if(!Take('{'))return false;
        if(!Take('}')){
            do {
                std::string key,value;
                if(!String(key)||key.empty()||!Take(':')||!String(value)||!next.emplace(std::move(key),std::move(value)).second)return false;
            }while(Take(','));
            if(!Take('}'))return false;
        }
        Space();if(pos!=s.size())return false;
        out=std::move(next);return true;
    }
};
bool Read(const fs::path& path,std::string& out){
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto n=file.tellg();
    if(n<=0||n>static_cast<std::streamoff>(maxBytes))return false;
    out.resize(static_cast<std::size_t>(n));file.seekg(0);return bool(file.read(out.data(),static_cast<std::streamsize>(out.size())));
}
bool ValidId(std::string_view s){
    return !s.empty()&&s.size()<=48&&std::all_of(s.begin(),s.end(),[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-';});
}
}
bool ParseCatalog(std::string_view bytes,Catalog& result){return bytes.size()<=maxBytes&&Reader(bytes).Object(result);}
void Localization::Load(const fs::path& plugins){
    languages_={{"English","English",{}}};selected_=0;config_.clear();
    if(plugins.empty())return;
    config_=plugins/"ACCMenu.ini";
    const auto dir=plugins/"ACCMenu"/"Languages";
    std::error_code ec;
    for(fs::directory_iterator it(dir,ec),end;!ec&&it!=end;it.increment(ec)){
        if(it->path().extension()!=".json"||!it->is_regular_file(ec))continue;
        auto raw=it->path().stem().u8string(); std::string id(raw.begin(),raw.end());if(!ValidId(id))continue;
        std::string bytes;Catalog data;
        if(!Read(it->path(),bytes)||!ParseCatalog(bytes,data))continue;
        auto name=data.find("_language_name");
        if(name==data.end()||name->second.empty())continue;
        auto label=name->second;
        data.erase(name);
        if(id=="English")languages_.front()={id,std::move(label),std::move(data)};
        else languages_.push_back({std::move(id),std::move(label),std::move(data)});
    }
    std::sort(languages_.begin()+1,languages_.end(),[](const auto& a,const auto& b){return a.id<b.id;});
    std::string pref;
    if(Read(config_,pref)){
        if(pref.starts_with("\xEF\xBB\xBF"))pref.erase(0,3);
        constexpr std::string_view key="Language=";
        if(pref.starts_with(key)){
            auto id=pref.substr(key.size());auto last=id.find_first_of("\r\n");if(last!=id.npos)id.resize(last);
            for(std::size_t i=0;i<languages_.size();++i)if(id==languages_[i].id){selected_=i;break;}
        }
    }
}
bool Localization::Select(std::size_t index){
    if(index>=languages_.size())return false;
    selected_=index;
    if(config_.empty())return false;
    // This is the companion's own one-line preference file, not the camera INI.
    std::ofstream file(config_,std::ios::binary|std::ios::trunc);
    if(!file)return false;
    file<<"Language="<<languages_[index].id<<"\r\n";file.flush();return bool(file);
}
std::string Localization::Translate(std::string_view english)const{
    const auto& lang=languages_[selected_].text;
    const auto match=lang.find(english);if(match!=lang.end()&&!match->second.empty())return match->second;
    // Preserve diagnostic payloads while translating known message prefixes.
    std::string_view prefix;
    const std::string* translated=nullptr;
    for(const auto& [key,value]:lang){
        if(!key.empty()&&key.back()==' '&&!value.empty()&&english.starts_with(key)&&key.size()>prefix.size()){
            prefix=key;translated=&value;
        }
    }
    if(translated&&prefix.size()<english.size())return *translated+Translate(english.substr(prefix.size()));
    return std::string(english);
}
}
