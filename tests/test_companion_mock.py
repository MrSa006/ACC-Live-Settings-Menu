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
#include <unistd.h>
#include <sys/stat.h>
#define __stdcall
#define MAX_PATH 260
using HMODULE=void*;using HANDLE=void*;using DWORD=unsigned long;using BOOL=int;using LONGLONG=long long;
struct LARGE_INTEGER{LONGLONG QuadPart;};
constexpr int GENERIC_READ=1,GENERIC_WRITE=2,OPEN_EXISTING=3,FILE_ATTRIBUTE_NORMAL=4,
MOVEFILE_REPLACE_EXISTING=8,MOVEFILE_WRITE_THROUGH=16,FILE_SHARE_READ=32,FILE_BEGIN=0,FALSE=0;
#define INVALID_HANDLE_VALUE nullptr
inline std::filesystem::path mockIni;
inline bool mockAbsent=false,mockMissingExport=false;
inline bool failActiveOpen=false,failBackupMove=false,failActiveWrite=false,failActiveFlush=false,failActiveTruncate=false;
inline HANDLE activeHandle=nullptr;
inline unsigned activeReplacements=0;
inline HMODULE GetModuleHandleW(const wchar_t*){return mockAbsent?nullptr:reinterpret_cast<void*>(1);}
inline void* GetProcAddress(HMODULE,const char*){return mockMissingExport?nullptr:reinterpret_cast<void*>(1);}
inline DWORD GetModuleFileNameW(HMODULE,wchar_t* out,DWORD size){
auto p=(mockIni.parent_path()/"AlternateConversationCamera.dll").wstring();
if(p.size()>=size)return size;
std::wcscpy(out,p.c_str());return static_cast<DWORD>(p.size());
}
inline DWORD GetLastError(){return 1;}
inline unsigned GetTempFileNameW(const wchar_t* dir,const wchar_t*,unsigned,wchar_t* out){
auto p=std::filesystem::path(dir)/"mock.tmp";
auto w=p.wstring();
if(w.size()>=MAX_PATH)return 0;
std::wcscpy(out,w.c_str());
auto f=std::fopen(p.c_str(),"wb");if(!f)return 0;std::fclose(f);return 1;
}
inline BOOL DeleteFileW(const wchar_t* path){std::error_code e;return std::filesystem::remove(std::filesystem::path(path),e);}
inline HANDLE CreateFileW(const wchar_t* p,int access,int share,void*,int disposition,int,void*){
auto path=std::filesystem::path(p);
if(disposition!=OPEN_EXISTING||access!=(GENERIC_READ|GENERIC_WRITE))return nullptr;
if(path==mockIni&&(failActiveOpen||share!=FILE_SHARE_READ))return nullptr;
auto file=std::fopen(path.c_str(),"r+b");
if(path==mockIni)activeHandle=file;
return file;
}
inline BOOL GetFileSizeEx(HANDLE h,LARGE_INTEGER* size){
auto f=static_cast<FILE*>(h);
if(std::fflush(f))return false;
struct stat st{};if(fstat(fileno(f),&st))return false;
size->QuadPart=st.st_size;return true;
}
inline BOOL SetFilePointerEx(HANDLE f,LARGE_INTEGER off,LARGE_INTEGER*,DWORD origin){
return origin==FILE_BEGIN&&std::fseek(static_cast<FILE*>(f),static_cast<long>(off.QuadPart),SEEK_SET)==0;
}
inline BOOL ReadFile(HANDLE f,void* bytes,DWORD n,DWORD* got,void*){
*got=std::fread(bytes,1,n,static_cast<FILE*>(f));return !std::ferror(static_cast<FILE*>(f));
}
inline BOOL WriteFile(HANDLE f,const void* bytes,DWORD n,DWORD* written,void*){
if(f==activeHandle&&failActiveWrite){
    failActiveWrite=false;*written=std::fwrite(bytes,1,n/2,static_cast<FILE*>(f));return false;
}
*written=std::fwrite(bytes,1,n,static_cast<FILE*>(f));return *written==n;
}
inline BOOL SetEndOfFile(HANDLE h){
if(h==activeHandle&&failActiveTruncate){failActiveTruncate=false;return false;}
auto f=static_cast<FILE*>(h);auto end=std::ftell(f);if(end<0||std::fflush(f))return false;
return ftruncate(fileno(f),end)==0;
}
inline BOOL FlushFileBuffers(HANDLE f){
if(f==activeHandle&&failActiveFlush){failActiveFlush=false;return false;}
return std::fflush(static_cast<FILE*>(f))==0;
}
inline BOOL CloseHandle(HANDLE f){if(f==activeHandle)activeHandle=nullptr;return std::fclose(static_cast<FILE*>(f))==0;}
inline BOOL MoveFileExW(const wchar_t* from,const wchar_t* to,int){
auto dest=std::filesystem::path(to);
if(dest==mockIni){++activeReplacements;return false;}
if(failBackupMove)return false;
std::error_code e;std::filesystem::rename(std::filesystem::path(from),dest,e);return !e;
}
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
inline bool BeginCombo(const char*,const char*){return false;}
inline void EndCombo(){}
inline bool Selectable(const char*,bool){return false;}
inline bool Checkbox(const char*,bool*){return false;}
inline bool editNextInt=false;
inline int nextInt=0;
inline bool InputInt(const char*,int* value,int,int){if(!editNextInt)return false;editNextInt=false;*value=nextInt;return true;}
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
  // Model Vortex deployment: the mod staging file and deployed file must retain
  // the same inode and reflect each other's edits after saving.
  auto staging=mockIni.parent_path()/"staging.ini";
  std::filesystem::create_hard_link(mockIni,staging);
  assert(std::filesystem::equivalent(mockIni,staging));
  g_draft[20]=0;
  Save();assert(g_doc.values[20]==0&&Live::writes==0);
  std::string bytes,backup;assert(ReadIniBytes(mockIni,bytes));
  auto bak=mockIni;bak+=".accmenu.bak";assert(ReadIniBytes(bak,backup)&&backup==original);
  assert(bytes==g_doc.bytes&&bytes!=original);
  assert(std::filesystem::equivalent(mockIni,staging));
  assert(!std::filesystem::equivalent(mockIni,bak));
  assert(std::filesystem::hard_link_count(mockIni)==2);
  std::string staged;assert(ReadIniBytes(staging,staged)&&staged==bytes);
  assert(activeReplacements==0);
  // Verify no loss if opening the file or committing the backup fails.
  std::string error;
  failActiveOpen=true;assert(!SaveIniInPlace(mockIni,bytes,original,error));failActiveOpen=false;
  failBackupMove=true;assert(!SaveIniInPlace(mockIni,bytes,original,error));failBackupMove=false;
  assert(ReadIniBytes(mockIni,staged)&&staged==bytes);
  // Simulate failure after a partial write, after truncation and during flush.
  for(bool* failure:{&failActiveWrite,&failActiveTruncate,&failActiveFlush}){
    *failure=true;
    assert(!SaveIniInPlace(mockIni,bytes,original,error));
    assert(error.find("original contents restored")!=error.npos);
    assert(ReadIniBytes(mockIni,staged)&&staged==bytes);
    assert(ReadIniBytes(bak,backup)&&backup==bytes);
    assert(std::filesystem::equivalent(mockIni,staging));
  }
  // A shorter new value must truncate old bytes; a longer value must extend.
  const std::string extended=bytes+"\n; longer file\n";
  assert(SaveIniInPlace(mockIni,bytes,extended,error));
  assert(ReadIniBytes(staging,staged)&&staged==extended);
  assert(SaveIniInPlace(mockIni,extended,bytes,error));
  assert(ReadIniBytes(staging,staged)&&staged==bytes);
  assert(std::filesystem::equivalent(mockIni,staging)&&activeReplacements==0);
  // Even if a previous backup was accidentally hardlinked to the active file,
  // commit only the backup directory entry, never rewrite through the alias.
  std::filesystem::remove(bak);
  std::filesystem::create_hard_link(mockIni,bak);
  assert(SaveIniInPlace(mockIni,bytes,extended,error));
  assert(!std::filesystem::equivalent(mockIni,bak));
  assert(ReadIniBytes(bak,backup)&&backup==bytes);
  assert(SaveIniInPlace(mockIni,extended,bytes,error));
  // Missing deployed INI: show recoverable backup and never silently recreate it.
  std::filesystem::remove(mockIni);Reload();
  assert(!g_loaded&&g_status.find("valid .accmenu.bak")!=g_status.npos);
  assert(!SaveIniInPlace(mockIni,bytes,original,error)&&!std::filesystem::exists(mockIni));
  std::filesystem::create_hard_link(staging,mockIni);Reload();assert(g_loaded);
  // Clamp edited zoom values without mutating the INI or other fields.
  ImGuiMCP::nextInt=200;ImGuiMCP::editNextInt=true;RenderField(8);assert(g_draft[8]==179);
  ImGuiMCP::nextInt=-5;ImGuiMCP::editNextInt=true;RenderField(8);assert(g_draft[8]==1);
  g_draft=g_doc.values;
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
  std::cout<<"PASS: mocked menu; hardlink-preserving save; verified separate backup; open/backup/write/truncate/flush failures; rollback; missing INI; size changes; zoom clamp; conflict refusal; live task gating.\n";
}
'''
with tempfile.TemporaryDirectory() as tmp:
    folder=pathlib.Path(tmp)
    for name,data in headers.items():
        p=folder/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(data)
    cpp=folder/"test.cpp";cpp.write_text(test)
    ini=folder/"AlternateConversationCamera.ini";shutil.copyfile(sys.argv[1],ini)
    exe=folder/"test"
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++20","-Wall","-Wextra","-Werror","-I",str(folder),"-I",str(root/"src"),str(cpp),str(root/"src/IniModel.cpp"),str(root/"src/IniStorage.cpp"),str(root/"src/Localization.cpp"),"-o",str(exe)],check=True)
    subprocess.run([str(exe),str(ini)],check=True)
