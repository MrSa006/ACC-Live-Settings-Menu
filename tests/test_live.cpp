#include "LiveMap.h"
#include <cassert>
#include <iostream>
#include <vector>
using namespace ACCMenu;
using namespace ACCMenu::Live;
int main(){
    const auto defaults=Defaults();
    auto raw=Encode(defaults);assert(raw);
    assert(Decode(*raw)==defaults);
    auto draft=defaults;
    draft[2]=1;draft[3]=0;draft[5]=0;draft[11]=-12.75;draft[20]=0;
    auto next=Encode(draft);assert(next);
    assert(Decode(*next)==Canonical(draft));
    assert((*next)[11]==std::bit_cast<std::uint32_t>(-12.0f));
    auto invalid=draft;invalid[8]=0;assert(!Encode(invalid));
    invalid=draft;invalid[20]=2;assert(!Encode(invalid));
    invalid=draft;invalid[11]=NAN;assert(!Encode(invalid));
    auto bad=*raw;bad[2]=2;assert(!Decode(bad));
    bad=*raw;bad[8]=0x7fc00000;assert(!Decode(bad));

    auto state=*raw;
    std::vector<std::size_t> changed;
    auto cas=[&](auto i,auto old,auto value){
        if(state[i]!=old)return false;
        changed.push_back(i);state[i]=value;return true;
    };
    auto read=[&]()->std::optional<Raw>{return state;};
    assert(Commit(*raw,*next,cas,read)==Transaction::Applied);
    assert(state==*next);
    assert((changed==std::vector<std::size_t>{3,5,20,11,2}));
    // If a write fails, all completed writes are reverted.
    state=*raw;changed.clear();
    auto fail=[&](auto i,auto old,auto value){if(i==11)return false;return cas(i,old,value);};
    assert(Commit(*raw,*next,fail,read)==Transaction::RolledBack);
    assert(state==*raw);
    // If another writer changes a modified field, do not overwrite it.
    state=*raw;changed.clear();
    auto conflict=[&](auto i,auto old,auto value){
        if(i==11){state[3]=2;return false;}
        return cas(i,old,value);
    };
    assert(Commit(*raw,*next,conflict,read)==Transaction::Conflict);
    assert(state[3]==2&&state[5]==(*raw)[5]&&state[20]==(*raw)[20]);
    std::cout<<"PASS: mapping, encoding, integer offsets, validation, ordered writes, rollback, conflict refusal.\n";
}
