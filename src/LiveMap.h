#pragma once
#include "IniModel.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

namespace ACCMenu::Live {
enum class Type { Bool8, F32, I32 };
struct Entry { std::string_view key; std::uint32_t rva; Type type; };
inline constexpr auto FileSHA = "0992a6f57ff47ecdb2d815d0997a05059d6814e9b0f1bd8a755de07d93cef54e";
inline constexpr auto LoaderSHA = "77338c62872102aa17c773f01b886767bf0983b912eaa79f6e54f7adbafadbd3";
inline constexpr std::size_t FileSize = 288256;
inline constexpr std::uint32_t ImageSize = 0x4e000, CodeRVA = 0x166c2, CodeSize = 1794;
inline constexpr std::uint32_t DataRVA = 0x43000, DataSize = 20132;
inline constexpr std::array<Entry, Fields.size()> Map{{
    {"fCameraSpeed", 0x43db4, Type::F32},
    {"bLockOn", 0x43da5, Type::Bool8},
    {"bForceFirstPerson", 0x43da7, Type::Bool8},
    {"bForceThirdPerson", 0x45bbe, Type::Bool8},
    {"bSmoothTransition", 0x43da6, Type::Bool8},
    {"bSwitchTarget", 0x45bbf, Type::Bool8},
    {"bHeadTracking", 0x43dc1, Type::Bool8},
    {"bConversationHT", 0x43dc0, Type::Bool8},
    {"u1stZoom", 0x43db8, Type::F32},
    {"u3rdZoom", 0x43dbc, Type::F32},
    {"uDragonZoom", 0x43dcc, Type::F32},
    {"iAddOverShoulderPosX", 0x43dd0, Type::F32},
    {"iAddOverShoulderPosY", 0x45d20, Type::F32},
    {"iAddOverShoulderPosZ", 0x43db0, Type::F32},
    {"iHumanCamOffsetX", 0x45d1c, Type::F32},
    {"iHumanCamOffsetY", 0x45d18, Type::F32},
    {"iHumanCamOffsetZ", 0x43dc8, Type::F32},
    {"iCreatureCamOffsetX", 0x45d24, Type::F32},
    {"iCreatureCamOffsetY", 0x45d28, Type::F32},
    {"iCreatureCamOffsetZ", 0x43dc4, Type::F32},
    {"bLetterBox", 0x43dc2, Type::Bool8},
    {"uLetterBoxThickness", 0x43dd4, Type::I32},
    {"uLetterBoxSpeed", 0x43dac, Type::I32},
    {"iMessagePosX", 0x43da8, Type::F32},
    {"iMessagePosY", 0x43da0, Type::F32},
    {"bHideDialogueMenu", 0x43da4, Type::Bool8},
}};
constexpr std::size_t Width(Type type) { return type==Type::Bool8?1:4; }
static_assert([]{
    for(std::size_t i=0;i<Map.size();++i){
        const auto& e=Map[i]; const auto n=Width(e.type);
        if(e.key!=Fields[i].key||e.rva<DataRVA||e.rva+n>DataRVA+DataSize||e.rva%n!=0)return false;
        if((e.type==Type::Bool8)!=(Fields[i].kind==Kind::Toggle))return false;
        for(std::size_t j=0;j<i;++j)
            if(e.rva<Map[j].rva+Width(Map[j].type)&&Map[j].rva<e.rva+n)return false;
    }
    return true;
}());
using Raw = std::array<std::uint32_t, Map.size()>;
inline Values Canonical(Values v){for(auto& x:v)x=std::trunc(x);return v;}
inline std::optional<Raw> Encode(const Values& v){
    Raw result{};
    for(std::size_t i=0;i<Map.size();++i){
        const auto x=v[i];
        if(!std::isfinite(x)||x<Fields[i].minimum||x>Fields[i].maximum||
           (Map[i].type==Type::Bool8&&x!=0&&x!=1))return {};
        const auto n=std::trunc(x);
        switch(Map[i].type){
        case Type::Bool8:result[i]=static_cast<std::uint32_t>(n);break;
        case Type::I32:result[i]=std::bit_cast<std::uint32_t>(static_cast<std::int32_t>(n));break;
        case Type::F32:result[i]=std::bit_cast<std::uint32_t>(static_cast<float>(n));break;
        }
    }
    return result;
}
inline std::optional<Values> Decode(const Raw& raw){
    Values result{};
    for(std::size_t i=0;i<Map.size();++i){
        switch(Map[i].type){
        case Type::Bool8:if(raw[i]>1)return {};result[i]=raw[i];break;
        case Type::I32:result[i]=std::bit_cast<std::int32_t>(raw[i]);break;
        case Type::F32:result[i]=std::bit_cast<float>(raw[i]);break;
        }
        if(!std::isfinite(result[i]))return {};
    }
    return result;
}
enum class Transaction { Applied, RolledBack, Conflict };
// Compare/exchange each changed slot; turn flags off before turning others on.
// Roll back only slots that still contain the value written by this operation.
template<class CompareExchange, class ReadAll>
Transaction Commit(const Raw& before,const Raw& desired,CompareExchange cas,ReadAll read){
    std::array<std::size_t,Map.size()> changed{};
    std::size_t count=0;
    auto rollback=[&]{
        bool good=true;
        while(count){const auto i=changed[--count];if(!cas(i,desired[i],before[i]))good=false;}
        const auto now=read();
        return good&&now&&*now==before?Transaction::RolledBack:Transaction::Conflict;
    };
    for(int pass=0;pass<3;++pass){
        for(std::size_t i=0;i<Map.size();++i){
            if(before[i]==desired[i])continue;
            const int phase=Map[i].type!=Type::Bool8?1:(desired[i]==0?0:2);
            if(phase!=pass)continue;
            if(!cas(i,before[i],desired[i]))return rollback();
            changed[count++]=i;
        }
    }
    const auto now=read();
    if(!now||*now!=desired)return rollback();
    return Transaction::Applied;
}
}
