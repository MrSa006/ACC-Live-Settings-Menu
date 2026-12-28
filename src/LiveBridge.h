#pragma once
#include "LiveMap.h"
namespace ACCMenu::Live {
struct Result {
    bool verified=false;
    bool applied=false;
    std::string message;
    std::optional<Values> actual;
};
Result Probe();
Result Apply(const Values& draft);
}
