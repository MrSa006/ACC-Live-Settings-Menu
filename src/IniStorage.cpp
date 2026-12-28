#include "IniStorage.h"
#include <Windows.h>
#include <algorithm>
#include <fstream>

namespace ACCMenu {
namespace {
namespace fs=std::filesystem;
constexpr std::size_t MaxIniSize=1024*1024;
struct File {
    HANDLE handle=INVALID_HANDLE_VALUE;
    explicit File(HANDLE h):handle(h){}
    File(const File&)=delete;
    File& operator=(const File&)=delete;
    ~File(){close();}
    explicit operator bool() const {return handle!=INVALID_HANDLE_VALUE;}
    bool close(){
        if(handle==INVALID_HANDLE_VALUE)return true;
        const auto h=handle;
        handle=INVALID_HANDLE_VALUE;
        return ::CloseHandle(h)!=FALSE;
    }
};
bool SeekStart(HANDLE file){
    LARGE_INTEGER zero{};
    return ::SetFilePointerEx(file,zero,nullptr,FILE_BEGIN)!=FALSE;
}
bool ReadLocked(HANDLE file,std::string& bytes){
    LARGE_INTEGER size{};
    if(!::GetFileSizeEx(file,&size)||size.QuadPart<=0||
       size.QuadPart>static_cast<LONGLONG>(MaxIniSize)||!SeekStart(file))return false;
    bytes.resize(static_cast<std::size_t>(size.QuadPart));
    std::size_t offset=0;
    while(offset<bytes.size()){
        DWORD got{};
        if(!::ReadFile(file,bytes.data()+offset,static_cast<DWORD>(bytes.size()-offset),&got,nullptr)||!got)
            return false;
        offset+=got;
    }
    return true;
}
bool WriteLocked(HANDLE file,std::string_view bytes){
    if(bytes.empty()||bytes.size()>MaxIniSize||!SeekStart(file))return false;
    std::size_t offset=0;
    while(offset<bytes.size()){
        DWORD written{};
        if(!::WriteFile(file,bytes.data()+offset,static_cast<DWORD>(bytes.size()-offset),&written,nullptr)||!written)
            return false;
        offset+=written;
    }
    // Truncate only after the full new content has been written. The original
    // file handle, file ID and every hardlink remain intact.
    return ::SetEndOfFile(file)&&::FlushFileBuffers(file);
}
bool MakeBackup(const fs::path& path,std::string_view before,std::string& error){
    // The backup MUST be a separate file. Never overwrite a potentially
    // hardlinked .bak in place. Stage it, verify, then replace only the backup
    // name; never rename or delete the active INI.
    wchar_t name[MAX_PATH]{};
    if(!::GetTempFileNameW(path.parent_path().wstring().c_str(),L"ACM",0,name)){
        error="Could not create backup staging file. Win32 error "+std::to_string(::GetLastError());
        return false;
    }
    struct Temp {
        const wchar_t* name;
        ~Temp(){if(name)::DeleteFileW(name);}
    } temp{name};
    {
        File file(::CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,nullptr,
                               OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
        std::string readback;
        if(!file||!WriteLocked(file.handle,before)||!ReadLocked(file.handle,readback)||readback!=before||!file.close()){
            error="Could not write and verify independent backup. Active INI unchanged.";
            return false;
        }
    }
    auto backup=path;backup+=L".accmenu.bak";
    if(!::MoveFileExW(name,backup.wstring().c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        error="Could not commit backup. Active INI unchanged. Win32 error "+std::to_string(::GetLastError());
        return false;
    }
    temp.name=nullptr;
    std::string saved;
    if(!ReadIniBytes(backup,saved)||saved!=before){
        error="Backup readback failed. Active INI unchanged.";
        return false;
    }
    return true;
}
}

bool ReadIniBytes(const fs::path& path,std::string& bytes){
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto size=file.tellg();
    if(size<=0||size>static_cast<std::streamoff>(MaxIniSize))return false;
    bytes.resize(static_cast<std::size_t>(size));
    file.seekg(0);
    return static_cast<bool>(file.read(bytes.data(),static_cast<std::streamsize>(bytes.size())));
}

bool SaveIniInPlace(const fs::path& path,std::string_view before,std::string_view after,std::string& error){
    error.clear();
    if(before.empty()||after.empty()||before.size()>MaxIniSize||after.size()>MaxIniSize){
        error="Invalid INI size. No change made.";return false;
    }
    // OPEN_EXISTING (never create a missing deployed INI). While this handle
    // is alive, other readers are allowed, but writers and rename/deletion
    // requests are denied by Windows sharing rules.
    File active(::CreateFileW(path.wstring().c_str(),GENERIC_READ|GENERIC_WRITE,
                             FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    if(!active){
        error="Could not open the existing INI for saving. Win32 error "+std::to_string(::GetLastError())+
              ". Check deployment/permissions; no file replaced.";
        return false;
    }
    std::string current;
    if(!ReadLocked(active.handle,current)||current!=before){
        error="INI changed outside this menu. Reload before saving.";return false;
    }
    if(!MakeBackup(path,before,error))return false;
    // Re-check the still-locked handle immediately before modification.
    if(!ReadLocked(active.handle,current)||current!=before){
        error="INI changed before save. No change made.";return false;
    }
    // Reserve capacity before writing to avoid an allocation after mutation.
    current.reserve(std::max(before.size(),after.size()));
    if(WriteLocked(active.handle,after)&&ReadLocked(active.handle,current)&&current==after){
        return true;
    }
    // On failure, try to restore the old bytes through the SAME locked handle.
    // The already verified .bak is independent and is never mutated here.
    if(WriteLocked(active.handle,before)&&ReadLocked(active.handle,current)&&current==before){
        error="INI save failed; original contents restored. Backup retained.";return false;
    }
    error="INI save failed and rollback could not be verified. Close Skyrim and restore the .accmenu.bak file before restarting.";
    return false;
}
}
