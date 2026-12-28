"""Compile actual menu/INI code against small mock Win32/SKSE/Menu Framework APIs.
Not a Windows ABI, MSVC, or game test; operates only in a temporary directory.
Usage: python tests/test_companion_mock.py path/to/AlternateConversationCamera.ini
"""
import os, pathlib, shutil, subprocess, sys, tempfile
root=pathlib.Path(__file__).resolve().parents[1]
if len(sys.argv)!=2:
    raise SystemExit("Pass the original 2.4.9 INI path.")
headers={
"RE/Skyrim.h":r'''
#pragma once
#include <string_view>
namespace RE {
struct BSFixedString {const char* str;explicit BSFixedString(const char* s):str(s){}};
inline bool mockDialogue=false;
struct UI {
    static UI* GetSingleton(){static UI ui;return &ui;}
    bool IsMenuOpen(const BSFixedString& s){return mockDialogue&&std::string_view(s.str)=="Dialogue Menu";}
};
}
''',
"format":"#pragma once\n", # mock framework does not use std::format
"SKSE/SKSE.h":r'''
#pragma once
#include <filesystem>
#include <optional>
#include <functional>
namespace REL {struct Version{int a,b,c,d; unsigned pack()const{return 0x1234;}};}
namespace SKSE {
namespace log {
template<class... T>void info(T&&...){}
template<class... T>void warn(T&&...){}
template<class... T>void error(T&&...){}
inline std::optional<std::filesystem::path> log_directory(){return std::nullopt;}
}
struct LoadInterface { REL::Version RuntimeVersion()const{return {1,7,104,0};} };
struct MessagingInterface {
  struct Message {unsigned type;}; enum {kPostPostLoad,kDataLoaded,kPreLoadGame,kPostLoadGame,kNewGame};
  bool RegisterListener(const char*,void(*)(Message*)){return true;}
};
inline MessagingInterface* GetMessagingInterface(){static MessagingInterface i;return &i;}
inline void Init(const LoadInterface*){}
inline std::function<void()> mockTask;
struct TaskInterface {void AddTask(std::function<void()> task)const{mockTask=std::move(task);}};
inline TaskInterface* GetTaskInterface(){static TaskInterface i;return &i;}
inline void RunTask(){auto task=std::move(mockTask);if(task)task();}
}
#define SKSEPluginInfo(...)
#define SKSEPluginLoad(...) bool SKSEPluginLoad(__VA_ARGS__)
''',
"spdlog/sinks/basic_file_sink.h":r'''
#pragma once
#include <memory>
#include <string>
namespace spdlog {
namespace level{enum level_enum{info};}
namespace sinks{struct basic_file_sink_mt{basic_file_sink_mt(std::string,bool){}};}
struct logger{
logger(const char*,std::shared_ptr<sinks::basic_file_sink_mt>){}
void set_level(level::level_enum){}
void flush_on(level::level_enum){}
};
inline void set_default_logger(std::shared_ptr<logger>){}
}
''',
"Windows.h":r'''
#pragma once
#include <filesystem>
#include <cstring>
#include <cstdio>
#include <cwchar>
#include <string>
#include <system_error>
#define __stdcall
#define MAX_PATH 260
using HMODULE=void*;using HANDLE=void*;using DWORD=unsigned long;using BOOL=int;
constexpr int GENERIC_WRITE=1,TRUNCATE_EXISTING=2,FILE_ATTRIBUTE_NORMAL=3,
MOVEFILE_REPLACE_EXISTING=4,MOVEFILE_WRITE_THROUGH=8,FALSE=0;
#define INVALID_HANDLE_VALUE nullptr
inline std::filesystem::path mockIni;
inline bool mockAbsent=false,mockMissingExport=false;
inline HMODULE GetModuleHandleW(const wchar_t*){return mockAbsent?nullptr:reinterpret_cast<void*>(1);}
inline void* GetProcAddress(HMODULE,const char*){return mockMissingExport?nullptr:reinterpret_cast<void*>(1);}
inline DWORD GetModuleFileNameW(HMODULE,wchar_t* out,DWORD size){
auto p=(mockIni.parent_path()/"AlternateConversationCamera.dll").wstring();
if(p.size()>=size)return size;
std::wcscpy(out,p.c_str());return static_cast<DWORD>(p.size());
}
inline DWORD GetLastError(){return 1;}
inline unsigned GetTempFileNameW(const char* dir,const wchar_t*,unsigned,wchar_t* out){
auto p=std::filesystem::path(dir)/"mock.tmp";
auto w=p.wstring();
if(w.size()>=MAX_PATH)return 0;
std::wcscpy(out,w.c_str());
auto f=std::fopen(p.c_str(),"wb");if(!f)return 0;std::fclose(f);return 1;
}
inline BOOL DeleteFileW(const wchar_t* path){std::error_code e;return std::filesystem::remove(std::filesystem::path(path),e);}
inline HANDLE CreateFileW(const wchar_t* p,int,int,void*,int,int,void*){return std::fopen(std::filesystem::path(p).c_str(),"wb");}
inline BOOL WriteFile(HANDLE f,const void* bytes,DWORD n,DWORD* written,void*){
*written=std::fwrite(bytes,1,n,static_cast<FILE*>(f));return *written==n;
}
inline BOOL FlushFileBuffers(HANDLE f){return std::fflush(static_cast<FILE*>(f))==0;}
inline BOOL CloseHandle(HANDLE f){return std::fclose(static_cast<FILE*>(f))==0;}
inline BOOL CopyFileW(const char* from,const char* to,BOOL){std::error_code e;return std::filesystem::copy_file(from,to,std::filesystem::copy_options::overwrite_existing,e);}
inline BOOL MoveFileExW(const wchar_t* from,const char* to,int){std::error_code e;std::filesystem::rename(std::filesystem::path(from),to,e);return !e;}
''',
"SKSEMenuFramework.h":r'''
#pragma once
#include <string>
inline HMODULE GetMenuFrameworkModule(){return reinterpret_cast<void*>(1);}
inline unsigned mockRegistrations=0;
namespace SKSEMenuFramework {
inline void SetSection(std::string){}
inline void AddSectionItem(std::string,void(*)()){++mockRegistrations;}
}
namespace ImGuiMCP {
inline void TextUnformatted(const char*){}
inline void SeparatorText(const char*){}
inline bool Button(const char*){return false;}
inline void SameLine(){}
inline bool Checkbox(const char*,bool*){return false;}
inline bool InputInt(const char*,int*,int,int){return false;}
inline bool InputFloat(const char*,float*,float,float,const char*){return false;}
}
'''}
test=r'''
#include "main.cpp"
#include <cassert>
#include <iostream>
namespace ACCMenu::Live {
inline unsigned writes=0;
inline Values active=Defaults();
Result Probe(){return {true,false,"Verified (mock)",active};}
Result Apply(const Values& values){++writes;active=Canonical(values);return {true,true,"Applied (mock)",active};}
}
int main(int argc,char** argv){
  assert(argc==2);mockIni=argv[1];
  mockMissingExport=true;RegisterMenu();assert(!g_registered);
  mockMissingExport=false;RegisterMenu();assert(g_registered&&mockRegistrations==3);
  RegisterMenu();assert(mockRegistrations==3);
  mockAbsent=true;Reload();assert(!g_loaded);
  mockAbsent=false;Reload();assert(g_loaded&&g_draft==Defaults());
  const auto original=g_doc.bytes;
  g_draft[20]=0;
  Save();assert(g_doc.values[20]==0&&Live::writes==0);
  std::string bytes,backup;assert(ReadBytes(mockIni,bytes));
  auto bak=mockIni;bak+=".accmenu.bak";assert(ReadBytes(bak,backup)&&backup==original);
  assert(bytes==g_doc.bytes&&bytes!=original);
  // Externally altered file cannot be overwritten from the stale draft.
  {std::ofstream f(mockIni,std::ios::binary|std::ios::app);f<<"\n; external edit\n";}
  g_draft[20]=1;Save();assert(g_status.find("changed outside")!=g_status.npos);
  Reload();assert(g_loaded&&g_doc.values[20]==0);
  assert(g_doc.bytes.find("; external edit")!=g_doc.bytes.npos);
  // No game loaded: no task/writes.
  RequestLive();assert(!g_pending&&Live::writes==0);
  SKSE::MessagingInterface::Message loaded{SKSE::MessagingInterface::kPostLoadGame};
  OnMessage(&loaded);assert(g_gameReady);
  RE::mockDialogue=true;RequestLive();assert(g_pending);
  SKSE::RunTask();assert(!g_pending&&Live::writes==0);
  RE::mockDialogue=false;RequestLive();assert(g_pending);
  SKSE::MessagingInterface::Message unload{SKSE::MessagingInterface::kPreLoadGame};
  OnMessage(&unload);SKSE::RunTask();assert(!g_pending&&Live::writes==0);
  OnMessage(&loaded);RequestLive();SKSE::RunTask();
  assert(!g_pending&&Live::writes==1&&Live::active==g_draft);
  g_draft[20]=1;RequestLive();SKSE::RunTask();
  assert(Live::writes==2&&Live::active[20]==1&&g_doc.values[20]==0);
  RenderPage(Group::Camera);RenderPage(Group::Offsets);RenderPage(Group::Interface);
  std::cout<<"PASS: mocked menu registration, file load, staged save, backup, conflict refusal, task gating, session-only apply, render callbacks.\n";
}
'''
with tempfile.TemporaryDirectory() as tmp:
    folder=pathlib.Path(tmp)
    for name,data in headers.items():
        p=folder/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(data)
    cpp=folder/"test.cpp";cpp.write_text(test)
    ini=folder/"AlternateConversationCamera.ini";shutil.copyfile(sys.argv[1],ini)
    exe=folder/"test"
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++20","-Wall","-Wextra","-Werror","-I",str(folder),"-I",str(root/"src"),str(cpp),str(root/"src/IniModel.cpp"),"-o",str(exe)],check=True)
    subprocess.run([str(exe),str(ini)],check=True)
