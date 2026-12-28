#pragma once
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace ACCMenu {
enum class Group { Camera, Offsets, Interface };
enum class Kind { Toggle, Integer, Decimal };
struct Field {
    const char* key;
    const char* label;
    Group group;
    Kind kind;
    double shipped;
    double minimum;
    double maximum;
};
// Defaults match the user's original 2.4.9 INI, not the older 2022 source.
// Numeric limits are conservative editor limits, not claimed engine limits.
inline constexpr std::array<Field, 26> Fields{{
    {"fCameraSpeed", "Camera transition time (ms)", Group::Camera, Kind::Integer, 500, 100, 10000},
    {"bLockOn", "Lock on to dialogue target", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"bForceFirstPerson", "Force first person", Group::Camera, Kind::Toggle, 0, 0, 1},
    {"bForceThirdPerson", "Force third person", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"bSmoothTransition", "Smooth camera transition", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"bSwitchTarget", "Switch between player and target", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"bHeadTracking", "Head tracking in dialogue", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"bConversationHT", "Conversation head tracking only", Group::Camera, Kind::Toggle, 1, 0, 1},
    {"u1stZoom", "First-person zoom (lower = closer)", Group::Camera, Kind::Integer, 50, 1, 179},
    {"u3rdZoom", "Third-person zoom (lower = closer)", Group::Camera, Kind::Integer, 75, 1, 179},
    {"uDragonZoom", "Dragon zoom (lower = closer)", Group::Camera, Kind::Integer, 125, 1, 179},
    {"iAddOverShoulderPosX", "Third-person X (left/right)", Group::Offsets, Kind::Decimal, 30, -1000, 1000},
    {"iAddOverShoulderPosY", "Third-person Y (depth)", Group::Offsets, Kind::Decimal, 0, -1000, 1000},
    {"iAddOverShoulderPosZ", "Third-person Z (height)", Group::Offsets, Kind::Decimal, 0, -1000, 1000},
    {"iHumanCamOffsetX", "Humanoid fake first-person X", Group::Offsets, Kind::Decimal, 0, -1000, 1000},
    {"iHumanCamOffsetY", "Humanoid fake first-person Y", Group::Offsets, Kind::Decimal, 5, -1000, 1000},
    {"iHumanCamOffsetZ", "Humanoid fake first-person Z", Group::Offsets, Kind::Decimal, 5, -1000, 1000},
    {"iCreatureCamOffsetX", "Creature fake first-person X", Group::Offsets, Kind::Decimal, 0, -1000, 1000},
    {"iCreatureCamOffsetY", "Creature fake first-person Y", Group::Offsets, Kind::Decimal, 0, -1000, 1000},
    {"iCreatureCamOffsetZ", "Creature fake first-person Z", Group::Offsets, Kind::Decimal, 15, -1000, 1000},
    {"bLetterBox", "Letterbox (black bars)", Group::Interface, Kind::Toggle, 1, 0, 1},
    {"uLetterBoxThickness", "Letterbox thickness", Group::Interface, Kind::Integer, 175, 0, 2000},
    {"uLetterBoxSpeed", "Letterbox animation speed", Group::Interface, Kind::Integer, 5, 1, 100},
    {"iMessagePosX", "Notification X", Group::Interface, Kind::Decimal, -601, -4000, 4000},
    {"iMessagePosY", "Notification Y", Group::Interface, Kind::Decimal, -400, -4000, 4000},
    {"bHideDialogueMenu", "Hide dialogue options while NPC speaks", Group::Interface, Kind::Toggle, 1, 0, 1},
}};
using Values = std::array<double, Fields.size()>;
struct Slice { std::size_t begin{}, end{}; };
struct Document {
    std::string bytes;
    Values values{};
    std::array<Slice, Fields.size()> where{};
};
Values Defaults();
bool Parse(std::string_view bytes, Document& out, std::string& error);
bool Validate(const Document& original, const Values& values, std::string& error);
bool Patch(const Document& original, const Values& values, std::string& output, std::string& error);
}
