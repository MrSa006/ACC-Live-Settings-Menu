#include "LiveBridge.h"
#include <Windows.h>
#include <bcrypt.h>
#include <intrin.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <limits>

namespace ACCMenu::Live {
namespace {
// Accessed only from SKSE game-thread operations. A conflict disables live
// writes for the remainder of this process.
bool faulted=false;
struct HashHandles {
    BCRYPT_ALG_HANDLE alg{};
    BCRYPT_HASH_HANDLE hash{};
    std::vector<UCHAR> object;
    ~HashHandles(){if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);}
};
std::string SHA256(const void* bytes,std::size_t length){
    if(length>std::numeric_limits<ULONG>::max())return {};
    HashHandles h;
    if(BCryptOpenAlgorithmProvider(&h.alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return {};
    DWORD objectLength{},received{};
    if(BCryptGetProperty(h.alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&objectLength),sizeof(objectLength),&received,0)<0||
        received!=sizeof(objectLength)||objectLength==0)return {};
    h.object.resize(objectLength);
    if(BCryptCreateHash(h.alg,&h.hash,h.object.data(),objectLength,nullptr,0,0)<0||
       BCryptHashData(h.hash,const_cast<PUCHAR>(static_cast<const UCHAR*>(bytes)),static_cast<ULONG>(length),0)<0)return {};
    std::array<UCHAR,32> digest{};
    if(BCryptFinishHash(h.hash,digest.data(),static_cast<ULONG>(digest.size()),0)<0)return {};
    constexpr char hex[]="0123456789abcdef";
    std::string out;
    for(auto b:digest){out+=hex[b>>4];out+=hex[b&15];}
    return out;
}
bool ReadAt(std::uintptr_t address,void* dest,std::size_t length){
    SIZE_T read{};
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),dest,length,&read)&&read==length;
}
bool OwnRange(std::uintptr_t base,std::uint32_t rva,std::size_t length,bool writable){
    if(rva>=ImageSize||length>ImageSize-rva)return false;
    const auto address=base+rva;
    MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(reinterpret_cast<const void*>(address),&m,sizeof(m)))return false;
    const auto region=reinterpret_cast<std::uintptr_t>(m.BaseAddress);
    if(m.AllocationBase!=reinterpret_cast<void*>(base)||m.Type!=MEM_IMAGE||m.State!=MEM_COMMIT||
       address<region||address-region>m.RegionSize||length>m.RegionSize-(address-region)||
       (m.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
    const auto protection=m.Protect&0xff;
    return writable?(protection==PAGE_READWRITE||protection==PAGE_WRITECOPY):
        (protection==PAGE_EXECUTE_READ||protection==PAGE_EXECUTE_WRITECOPY);
}
// The disk image AND the in-memory loader instructions must match. No pattern
// guessing, fallbacks, executable-page writes, hooks, or protection changes.
std::uintptr_t Verify(std::string& reason){
    const auto module=GetModuleHandleW(L"AlternateConversationCamera.dll");
    if(!module){reason="Original ACC DLL is not loaded.";return 0;}
    const auto base=reinterpret_cast<std::uintptr_t>(module);
    std::array<wchar_t,32768> path{};
    const auto n=GetModuleFileNameW(module,path.data(),static_cast<DWORD>(path.size()));
    if(!n||n>=path.size()){reason="Cannot identify the loaded ACC DLL.";return 0;}
    std::ifstream file(std::filesystem::path(std::wstring(path.data(),n)),std::ios::binary|std::ios::ate);
    if(!file||file.tellg()!=static_cast<std::streamoff>(FileSize)){
        reason="Unsupported ACC binary (file size). INI editing remains available.";return 0;
    }
    std::vector<std::uint8_t> bytes(FileSize);
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))||
        SHA256(bytes.data(),bytes.size())!=FileSHA){
        reason="Unsupported ACC binary (SHA-256). INI editing remains available.";return 0;
    }
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if(!ReadAt(base,&dos,sizeof(dos))||dos.e_magic!=IMAGE_DOS_SIGNATURE||
       dos.e_lfanew<0||dos.e_lfanew>4096||
       !ReadAt(base+static_cast<std::uint32_t>(dos.e_lfanew),&nt,sizeof(nt))||
       nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
       nt.OptionalHeader.SizeOfImage!=ImageSize){
        reason="Loaded ACC image header mismatch; live changes disabled.";return 0;
    }
    std::array<std::uint8_t,CodeSize> code{};
    if(!OwnRange(base,CodeRVA,code.size(),false)||!ReadAt(base+CodeRVA,code.data(),code.size())||
        SHA256(code.data(),code.size())!=LoaderSHA){
        reason="Loaded ACC instructions do not match the verified build; no writes.";return 0;
    }
    for(const auto& entry:Map)if(!OwnRange(base,entry.rva,Width(entry.type),true)){
        reason="ACC settings memory is not a verified writable image region; no writes.";return 0;
    }
    return base;
}
std::optional<Raw> ReadRaw(std::uintptr_t base){
    Raw raw{};
    for(std::size_t i=0;i<Map.size();++i){
        const auto& e=Map[i];
        if(!OwnRange(base,e.rva,Width(e.type),true)||!ReadAt(base+e.rva,&raw[i],Width(e.type)))return {};
    }
    return raw;
}
bool CAS(std::uintptr_t base,std::size_t i,std::uint32_t expected,std::uint32_t desired){
    const auto& e=Map[i];
    if(!OwnRange(base,e.rva,Width(e.type),true))return false;
    if(e.type==Type::Bool8)return static_cast<unsigned char>(_InterlockedCompareExchange8(
        reinterpret_cast<volatile char*>(base+e.rva),static_cast<char>(desired),static_cast<char>(expected)))==expected;
    static_assert(sizeof(long)==4);
    return std::bit_cast<std::uint32_t>(_InterlockedCompareExchange(
        reinterpret_cast<volatile long*>(base+e.rva),std::bit_cast<long>(desired),std::bit_cast<long>(expected)))==expected;
}
}
Result Probe(){
    Result r;
    if(faulted){r.message="Live editing locked after a conflict. Restart Skyrim.";return r;}
    const auto base=Verify(r.message);
    if(!base)return r;
    const auto raw=ReadRaw(base);
    if(raw)r.actual=Decode(*raw);
    if(!r.actual){r.message="Could not validate active ACC values; no writes.";return r;}
    r.verified=true;
    r.message="ACC 2.4.9 binary and settings verified. Live changes available.";
    return r;
}
Result Apply(const Values& draft){
    Result r;
    if(faulted){r.message="Live editing locked after a conflict. Restart Skyrim.";return r;}
    std::string error;
    const auto desired=Encode(draft);
    if(!desired||!Validate(Document{},draft,error)){
        r.message="Draft is not valid for live editing. "+error;return r;
    }
    const auto base=Verify(r.message);
    if(!base)return r;
    const auto before=ReadRaw(base);
    if(before)r.actual=Decode(*before);
    if(!before||!r.actual){r.message="Could not validate active ACC values; no writes.";return r;}
    // An unexpected fractional float / out-of-range value may indicate another
    // live writer or an unsupported configuration. Do not overwrite it.
    if(!Encode(*r.actual)||Canonical(*r.actual)!=*r.actual){
        r.message="Active ACC values outside the verified editor range; no writes.";return r;
    }
    r.verified=true;
    const auto outcome=Commit(*before,*desired,
        [base](auto i,auto old,auto next){return CAS(base,i,old,next);},
        [base]{return ReadRaw(base);});
    const auto after=ReadRaw(base);
    r.actual=after?Decode(*after):std::nullopt;
    r.applied=outcome==Transaction::Applied&&after&&*after==*desired;
    if(r.applied)r.message="Live settings applied and read back. Start a new dialogue.";
    else if(outcome==Transaction::RolledBack)r.message="Live update interrupted; original settings restored.";
    else {faulted=true;r.verified=false;r.message="Live value conflict. Live editing locked; restart Skyrim to restore saved INI.";}
    return r;
}
}
