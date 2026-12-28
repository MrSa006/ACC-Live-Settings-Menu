#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <Windows.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <exception>
#include <format>
#include <utility>
#include <string>
#include <string_view>
#include <memory>
#include <mutex>
#include <SKSEMenuFramework.h>
#include "IniModel.h"
#include "LiveBridge.h"

namespace {
namespace fs=std::filesystem;
namespace logger=SKSE::log;
using namespace ACCMenu;
Document g_doc;
Values g_draft{};
fs::path g_ini;
bool g_loaded=false, g_attempted=false, g_registered=false;
bool g_autoApply=false,g_autoDirty=false;
std::atomic_bool g_gameReady{false},g_pending{false};
std::atomic_uint g_generation{0};
std::mutex g_liveMutex;
Live::Result g_live{false,false,"Waiting for ACC verification.",{}};
Live::Result LiveSnapshot() {std::lock_guard lock(g_liveMutex);return g_live;}
void UpdateLive(Live::Result r) {
    logger::info("ACC live: {}",r.message);
    std::lock_guard lock(g_liveMutex);
    g_live=std::move(r);
}
void LiveNotice(std::string message) {
    logger::info("ACC live: {}",message);
    std::lock_guard lock(g_liveMutex);
    g_live.message=std::move(message);
}
void RequestLive(bool probeOnly=false) {
    if(g_pending.load())return;
    if(!probeOnly) {
        std::string error;
        if(!g_loaded||!Live::Encode(g_draft)||!Validate(g_doc,g_draft,error)){
            LiveNotice("Draft cannot be applied live. "+error);return;
        }
        if(!g_gameReady.load()){LiveNotice("Load a save or start a game before applying live.");return;}
    }
    const auto* task=SKSE::GetTaskInterface();
    if(!task){LiveNotice("SKSE task interface unavailable; use Save INI and restart.");return;}
    const auto draft=g_draft;
    const auto generation=g_generation.load();
    if(g_pending.exchange(true))return;
    try {
        task->AddTask([draft,generation,probeOnly]{
            struct PendingGuard{~PendingGuard(){g_pending.store(false);}} guard;
            try {
                if(probeOnly){UpdateLive(Live::Probe());return;}
                if(!g_gameReady.load()||generation!=g_generation.load()){
                    LiveNotice("Game state changed; apply again after loading.");return;
                }
                auto* ui=RE::UI::GetSingleton();
                if(!ui||ui->IsMenuOpen(RE::BSFixedString("Dialogue Menu"))||
                    ui->IsMenuOpen(RE::BSFixedString("Loading Menu"))||
                    ui->IsMenuOpen(RE::BSFixedString("Main Menu"))||
                    ui->IsMenuOpen(RE::BSFixedString("RaceSex Menu"))||
                    ui->IsMenuOpen(RE::BSFixedString("Fader Menu"))){
                    LiveNotice("Close dialogue or loading menus, then apply again.");return;
                }
                UpdateLive(Live::Apply(draft));
            } catch(const std::exception& e){LiveNotice(std::string("Live operation failed: ")+e.what());}
              catch(...){LiveNotice("Live operation failed; use Save INI and restart.");}
        });
    } catch(...) {g_pending.store(false);LiveNotice("Could not queue the live operation.");}
}
std::string g_status;

bool ReadBytes(const fs::path& path,std::string& bytes) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto size=file.tellg();
    if(size<=0||size>1024*1024)return false;
    bytes.resize(static_cast<std::size_t>(size));
    file.seekg(0);
    return static_cast<bool>(file.read(bytes.data(),static_cast<std::streamsize>(bytes.size())));
}
fs::path FindIni() {
    // Use the actual loaded module's location, never a hardcoded drive or path.
    HMODULE module=::GetModuleHandleW(L"AlternateConversationCamera.dll");
    if(!module)return {};
    std::array<wchar_t,32768> name{};
    const auto size=::GetModuleFileNameW(module,name.data(),static_cast<DWORD>(name.size()));
    if(!size||size>=name.size())return {};
    return fs::path(std::wstring(name.data(),size)).parent_path()/L"AlternateConversationCamera.ini";
}
void Reload() {
    g_autoDirty=false;
    g_attempted=true;
    g_loaded=false;
    g_ini=FindIni();
    if(g_ini.empty()) {g_status="Original Alternate Conversation Camera DLL is not loaded.";return;}
    std::string bytes,error;
    Document doc;
    if(!ReadBytes(g_ini,bytes)){g_status="Could not read the active AlternateConversationCamera.ini.";return;}
    if(!Parse(bytes,doc,error)){g_status=error;return;}
    g_doc=std::move(doc);
    g_draft=g_doc.values;
    g_loaded=true;
    g_status="Loaded INI values from the installed camera mod.";
    logger::info("Read all {} settings from the active ACC INI",Fields.size());
}

// Writes a same-directory temporary file, flushes it, checks for external
// changes, keeps a backup of the original, then replaces the INI.
// No memory writes, no camera calls, no hooks.
bool ReplaceIni(const fs::path& path,const std::string& before,const std::string& after,std::string& error) {
    std::string current;
    if(!ReadBytes(path,current)||current!=before){
        error="INI changed outside this menu. Reload before saving.";return false;
    }
    wchar_t tempName[MAX_PATH]{};
    if(!::GetTempFileNameW(path.parent_path().c_str(),L"ACM",0,tempName)){
        error="Cannot create a temporary INI file. Win32 error "+std::to_string(::GetLastError());return false;
    }
    const auto clean=[&]{::DeleteFileW(tempName);};
    HANDLE file=::CreateFileW(tempName,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE){
        clean();error="Cannot open temporary INI.";return false;
    }
    DWORD written{};
    const BOOL ok=::WriteFile(file,after.data(),static_cast<DWORD>(after.size()),&written,nullptr);
    const BOOL flushed=ok&&written==after.size()&&::FlushFileBuffers(file);
    ::CloseHandle(file);
    if(!flushed){
        clean();error="Cannot write or flush temporary INI.";return false;
    }
    if(!ReadBytes(path,current)||current!=before){
        clean();error="INI changed before save. Reload before saving.";return false;
    }
    auto backup=path;backup+=L".accmenu.bak";
    if(!::CopyFileW(path.c_str(),backup.c_str(),FALSE)){
        const auto code=::GetLastError();
        clean();error="Could not create INI backup. No change made. Win32 error "+std::to_string(code);return false;
    }
    if(!ReadBytes(backup,current)||current!=before||!ReadBytes(path,current)||current!=before){
        clean();error="INI or backup changed during save. Reload before saving.";return false;
    }
    if(!::MoveFileExW(tempName,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        const auto code=::GetLastError();
        clean();error="Could not replace the INI; backup retained. Win32 error "+std::to_string(code);return false;
    }
    if(!ReadBytes(path,current)||current!=after){
        error="Replacement made, but readback failed. Check the INI and .accmenu.bak before restarting.";return false;
    }
    return true;
}
void Save() {
    if(!g_loaded)return;
    if(g_draft==g_doc.values){g_status="No unsaved changes.";return;}
    std::string result,error;
    Document verified;
    if(!Patch(g_doc,g_draft,result,error)||!Parse(result,verified,error)){
        g_status=error;return;
    }
    if(FindIni()!=g_ini){g_status="The active INI path changed. Reload before saving.";return;}
    if(!ReplaceIni(g_ini,g_doc.bytes,result,error)){
        g_status=error;
        logger::warn("ACC INI save: {}",error);
        return;
    }
    g_doc=std::move(verified);
    g_draft=g_doc.values;
    const auto live=LiveSnapshot();
    g_status=live.actual&&*live.actual==Live::Canonical(g_doc.values)?
        "INI saved. Saved values already match the live settings.":
        "INI saved. Apply live to activate, or restart Skyrim.";
    logger::info("ACC INI saved and verified; previous file in .accmenu.bak");
}
void Text(const std::string& value) { ImGuiMCP::TextUnformatted(value.c_str()); }
void RenderField(std::size_t index) {
    const auto& f=Fields[index];
    auto& value=g_draft[index];
    const auto label=std::string(f.label)+"##"+f.key;
    if(f.kind==Kind::Toggle){
        bool checked=value!=0;
        if(ImGuiMCP::Checkbox(label.c_str(),&checked)){
            value=checked?1:0;
            // Keep camera options mutually consistent.
            if(index==2&&checked){g_draft[3]=0;g_draft[5]=0;}
            if(index==3&&checked)g_draft[2]=0;
            if(index==5&&checked){g_draft[1]=1;g_draft[2]=0;}
            if(index==1&&!checked)g_draft[5]=0;
        }
    }else{
        // The verified ACC loader uses integer conversion for all offsets too.
        // Preserve old fractional INI tokens unless the user edits the field.
        const auto bounded=std::clamp(value,static_cast<double>(std::numeric_limits<int>::min()),
            static_cast<double>(std::numeric_limits<int>::max()));
        int field=static_cast<int>(bounded);
        if(ImGuiMCP::InputInt(label.c_str(),&field,1,10))value=field;
    }
}
void RenderPage(Group group) {
    if(!g_attempted)Reload();
    ImGuiMCP::SeparatorText("Alternate Conversation Camera - Settings");
    Text("Apply live for this session. Save INI to keep settings after restart.");
    if(!g_loaded){
        Text(g_status);
        if(ImGuiMCP::Button("Retry loading INI"))Reload();
        return;
    }
    const auto live=LiveSnapshot();
    if(g_pending.load())Text("Live operation queued...");
    else Text(live.message);
    if(ImGuiMCP::Button("Apply live (no restart)")){g_autoDirty=false;RequestLive();}
    ImGuiMCP::SameLine();
    if(ImGuiMCP::Button("Check live support"))RequestLive(true);
    if(ImGuiMCP::Checkbox("Auto apply field changes",&g_autoApply))g_autoDirty=false;
    if(g_autoApply)Text("Close dialogue before editing. Auto apply does not save the INI.");
    if(ImGuiMCP::Button("Save INI"))Save();
    ImGuiMCP::SameLine();
    if(ImGuiMCP::Button("Reload draft from INI"))Reload();
    ImGuiMCP::SameLine();
    if(ImGuiMCP::Button("Load 2.4.9 defaults (draft)")){
        g_draft=Defaults();
        g_status="Defaults staged. Apply live or Save INI.";
        g_autoDirty=false;
    }
    if(!g_loaded){Text(g_status);return;}
    Text(g_status);
    if(g_draft!=g_doc.values)Text("Unsaved changes");
    if(live.actual) {
        if(*live.actual==Live::Canonical(g_draft))Text("Draft matches the last live readback.");
        else Text("Draft differs from the last live readback.");
        if(*live.actual!=Live::Canonical(g_doc.values))Text("Live values differ from saved INI.");
    } else if(!live.verified)Text("If live support is unavailable, save INI and restart.");
    if(!g_gameReady.load())Text("Live apply requires a loaded game.");
    if(live.actual&&!g_pending.load()&&ImGuiMCP::Button("Use last live readback as draft")){
        g_draft=*live.actual;g_autoDirty=false;
        g_status="Live values staged. Save INI to keep them.";
    }
    std::string validation;
    const auto draftValid=Validate(g_doc,g_draft,validation);
    if(!draftValid)Text("Cannot save: "+validation);
    else if(!Live::Encode(g_draft))Text("One or more values are outside the live editor range.");
    const auto before=g_draft;
    if(group==Group::Camera){
        ImGuiMCP::SeparatorText("Camera and dialogue behavior");
        Text("Lower transition time is faster. Smaller zoom values zoom in.");
        Text("Switch target requires lock-on, with force first person OFF.");
        Text("Do not enable both forced camera modes.");
    }else if(group==Group::Offsets){
        ImGuiMCP::SeparatorText("Camera offsets");
        Text("Third-person X/Y/Z and fake first-person offsets for humans and creatures.");
    }else{
        ImGuiMCP::SeparatorText("Letterbox and dialogue UI");
        Text("For no black bars, disable Letterbox. Notification offsets may be negative.");
    }
    for(std::size_t i=0;i<Fields.size();++i)if(Fields[i].group==group)RenderField(i);
    if(g_autoApply&&g_draft!=before)g_autoDirty=true;
    if(g_autoDirty&&!g_pending.load()&&g_gameReady.load()&&live.verified&&
        Live::Encode(g_draft)&&Validate(g_doc,g_draft,validation)){
        g_autoDirty=false;RequestLive();
    }
}
void SafeRender(Group group) noexcept {
    try {RenderPage(group);}
    catch(const std::exception& e){logger::error("ACC menu error: {}",e.what());}
    catch(...){logger::error("ACC menu: unexpected exception");}
}
void __stdcall CameraPage(){SafeRender(Group::Camera);}
void __stdcall OffsetsPage(){SafeRender(Group::Offsets);}
void __stdcall InterfacePage(){SafeRender(Group::Interface);}
void RegisterMenu() {
    if(g_registered)return;
    auto module=GetMenuFrameworkModule();
    if(!module){logger::warn("SKSE Menu Framework is not loaded");return;}
    // The API's ImGui wrappers call these exports directly. Verify all functions
    // we will use before registering a renderer to avoid a null function call.
    constexpr const char* required[]={"AddSectionItem","igTextUnformatted","igSeparatorText",
        "igButton","igSameLine","igCheckbox","igInputInt"};
    for(const auto* name:required)if(!::GetProcAddress(module,name)){
        logger::error("SKSE Menu Framework export missing: {}; menu not registered",name);return;
    }
    SKSEMenuFramework::SetSection("Alternate Conversation Camera");
    SKSEMenuFramework::AddSectionItem("Camera",CameraPage);
    SKSEMenuFramework::AddSectionItem("Offsets",OffsetsPage);
    SKSEMenuFramework::AddSectionItem("Interface",InterfacePage);
    g_registered=true;
    logger::info("ACC settings menu registered; 26 verified live/INI settings; no hooks");
}
void OnMessage(SKSE::MessagingInterface::Message* message) {
    if(!message)return;
    try {
        if(message->type==SKSE::MessagingInterface::kPostPostLoad||
            message->type==SKSE::MessagingInterface::kDataLoaded)RegisterMenu();
        switch(message->type){
        case SKSE::MessagingInterface::kDataLoaded:
            UpdateLive(Live::Probe());break;
        case SKSE::MessagingInterface::kPreLoadGame:
            g_gameReady.store(false);++g_generation;break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            ++g_generation;g_gameReady.store(true);UpdateLive(Live::Probe());break;
        default:break;
        }
    } catch(const std::exception& e){logger::error("ACC menu registration failed: {}",e.what());}
}
void InitializeLogging() {
    const auto dir=logger::log_directory();
    if(!dir)return;
    auto log=std::make_shared<spdlog::logger>("ACCMenu",std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir/"ACCMenu.log").string(),true));
    log->set_level(spdlog::level::info);
    log->flush_on(spdlog::level::info);
    spdlog::set_default_logger(std::move(log));
}
}
SKSEPluginInfo(
    .Version={2,0,0,0},
    .Name="ACCMenu",
    .Author="ACC Menu Companion",
    .StructCompatibility=SKSE::StructCompatibility::Dependent,
    .RuntimeCompatibility={REL::Version{1,7,104,0}}
)
SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    if(!skse||skse->RuntimeVersion().pack()!=REL::Version{1,7,104,0}.pack())return false;
    try {
        InitializeLogging();
        SKSE::Init(skse);
        auto* messaging=SKSE::GetMessagingInterface();
        if(!messaging||!messaging->RegisterListener("SKSE",OnMessage))return false;
        logger::info("ACCMenu 2.0.0 / Skyrim 1.7.104.0 loaded; verified ACC 2.4.9 live companion");
        return true;
    } catch(const std::exception& e){logger::error("ACCMenu load failed: {}",e.what());return false;}
}
