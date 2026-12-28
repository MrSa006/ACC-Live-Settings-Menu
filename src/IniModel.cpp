#include "IniModel.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <vector>

namespace ACCMenu {
namespace {
std::string_view Trim(std::string_view s) {
    const auto a=s.find_first_not_of(" \t\r");
    if (a==s.npos) return {};
    return s.substr(a,s.find_last_not_of(" \t\r")-a+1);
}
bool Same(std::string_view a, std::string_view b) {
    if (a.size()!=b.size()) return false;
    const auto low=[](char c){return c>='A'&&c<='Z'?static_cast<char>(c-'A'+'a'):c;};
    for (std::size_t i=0;i<a.size();++i) if(low(a[i])!=low(b[i])) return false;
    return true;
}
bool Number(std::string_view s, double& value, Kind kind) {
    if(s.empty()) return false;
    if(s.front()=='+') s.remove_prefix(1);
    if(s.empty()) return false;
    if(kind==Kind::Decimal) {
        // The legacy read uses a small numeric buffer. Read the actual number
        // without changing its spelling unless the user edits that field.
        auto result=std::from_chars(s.data(),s.data()+s.size(),value,std::chars_format::fixed);
        return result.ec==std::errc{}&&result.ptr==s.data()+s.size()&&std::isfinite(value)&&
            std::abs(value)<=1000000;
    }
    int v{};
    auto result=std::from_chars(s.data(),s.data()+s.size(),v);
    if(result.ec!=std::errc{}||result.ptr!=s.data()+s.size()) return false;
    if(kind==Kind::Toggle&&v!=0&&v!=1) return false;
    value=v;
    return true;
}
std::string Format(double v, Kind kind) {
    char buf[64]{};
    if(kind!=Kind::Decimal) {
        auto r=std::to_chars(buf,buf+sizeof(buf),static_cast<int>(v));
        return r.ec==std::errc{}?std::string(buf,r.ptr):std::string{};
    }
    auto r=std::to_chars(buf,buf+sizeof(buf),v,std::chars_format::fixed,3);
    if(r.ec!=std::errc{}) return {};
    std::string result(buf,r.ptr);
    while(!result.empty()&&result.back()=='0') result.pop_back();
    if(!result.empty()&&result.back()=='.') result.pop_back();
    if(result=="-0") result="0";
    return result;
}
}
Values Defaults() {
    Values result{};
    for(std::size_t i=0;i<Fields.size();++i)result[i]=Fields[i].shipped;
    return result;
}
bool Parse(std::string_view bytes, Document& out, std::string& error) {
    error.clear();
    if(bytes.empty()||bytes.size()>1024*1024||bytes.find('\0')!=bytes.npos) {
        error="Unsupported INI encoding or size (expected plain text/UTF-8).";return false;
    }
    Document next{};
    next.bytes=bytes;
    bool settings=false, seenSettings=false;
    std::array<bool,Fields.size()> seen{};
    std::size_t pos=bytes.starts_with("\xEF\xBB\xBF")?3:0;
    while(pos<bytes.size()) {
        auto end=bytes.find('\n',pos);
        if(end==bytes.npos)end=bytes.size();
        const auto raw=bytes.substr(pos,end-pos);
        const auto line=Trim(raw);
        if(!line.empty()&&line.front()=='[') {
            const auto close=line.find(']');
            settings=close!=line.npos&&Same(Trim(line.substr(1,close-1)),"Settings");
            if(settings&&seenSettings) {error="Duplicate [Settings] section.";return false;}
            if(settings)seenSettings=true;
        } else if(settings&&!line.empty()&&line.front()!=';'&&line.front()!='#') {
            const auto equal=raw.find('=');
            if(equal!=raw.npos) {
                const auto key=Trim(raw.substr(0,equal));
                for(std::size_t i=0;i<Fields.size();++i) {
                    if(!Same(key,Fields[i].key))continue;
                    if(seen[i]){error=std::string("Duplicate setting: ")+Fields[i].key;return false;}
                    auto tail=raw.substr(equal+1);
                    auto comment=tail.find_first_of(";#");
                    auto value=Trim(tail.substr(0,comment));
                    double numeric{};
                    if(!Number(value,numeric,Fields[i].kind)) {
                        error=std::string("Invalid numeric setting: ")+Fields[i].key;return false;
                    }
                    const std::size_t start=pos+static_cast<std::size_t>(value.data()-raw.data());
                    next.where[i]={start,start+value.size()};
                    next.values[i]=numeric;
                    seen[i]=true;
                    break;
                }
            }
        }
        pos=end+1;
    }
    if(!seenSettings){error="Missing [Settings] section.";return false;}
    for(std::size_t i=0;i<seen.size();++i)if(!seen[i]) {
        error=std::string("Missing 2.4.9 setting: ")+Fields[i].key;return false;
    }
    out=std::move(next);
    return true;
}
bool Validate(const Document& original,const Values& values,std::string& error) {
    error.clear();
    for (std::size_t i=0;i<Fields.size();++i) {
        const auto& f=Fields[i]; const double v=values[i];
        if(v==original.values[i])continue; // preserve existing custom values verbatim
        if(!std::isfinite(v)||v<f.minimum||v>f.maximum||
           (f.kind!=Kind::Decimal&&std::trunc(v)!=v)) {
            error=std::string("Value outside editor range: ")+f.label;return false;
        }
        if(f.kind==Kind::Decimal&&Format(v,f.kind).size()>7) {
            error=std::string("Use fewer decimal places: ")+f.label;return false;
        }
    }
    if(values[2]!=0&&values[3]!=0){error="Force first person and force third person cannot both be enabled.";return false;}
    if(values[5]!=0&&(values[1]==0||values[2]!=0)) {
        error="Switch target requires lock-on ON and force first person OFF.";return false;
    }
    return true;
}
bool Patch(const Document& original,const Values& values,std::string& output,std::string& error) {
    if(!Validate(original,values,error))return false;
    std::vector<std::size_t> edits;
    for(std::size_t i=0;i<Fields.size();++i)if(values[i]!=original.values[i])edits.push_back(i);
    std::sort(edits.begin(),edits.end(),[&](auto a,auto b){return original.where[a].begin>original.where[b].begin;});
    std::string result=original.bytes;
    for(auto i:edits){
        auto loc=original.where[i];
        result.replace(loc.begin,loc.end-loc.begin,Format(values[i],Fields[i].kind));
    }
    Document check;
    if(!Parse(result,check,error))return false;
    for(std::size_t i=0;i<Fields.size();++i) {
        if(std::abs(check.values[i]-values[i])>0.00051) {
            error=std::string("Round-trip validation failed: ")+Fields[i].key;return false;
        }
    }
    output=std::move(result);
    return true;
}
}
