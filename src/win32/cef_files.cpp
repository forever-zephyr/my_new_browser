#include "cef_files.hpp"
#include "win.hpp"
#include <aclapi.h>
#include <memory>

namespace mb::cef_files {

// Chromium's AppContainer policy grants this named capability to its sandboxed
// services. A ZIP carries no NTFS ACLs, so grant it access to runtime files only.
struct SidList {
    PSID* values{};
    DWORD size{};
    ~SidList(){
        if(values){
            for(DWORD i=0;i<size;++i)LocalFree(values[i]);
            LocalFree(values);
        }
    }
};

inline void allowRuntimeFile(const fs::path& path,PSID capability,DWORD access,bool directory=false){
    HANDLE raw=CreateFileW(path.c_str(),READ_CONTROL|WRITE_DAC|FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|(directory?FILE_FLAG_BACKUP_SEMANTICS:0),nullptr);
    if(raw==INVALID_HANDLE_VALUE)throw Error("Cannot set sandbox permissions on "+path.filename().string());
    std::unique_ptr<void,decltype(&CloseHandle)> file(raw,CloseHandle);
    BY_HANDLE_FILE_INFORMATION info{};
    if(!GetFileInformationByHandle(raw,&info) || (!directory && info.nNumberOfLinks!=1) ||
       (info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) ||
       bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=directory)
        throw Error("Expected an ordinary unpacked browser file");
    PACL current=nullptr;
    PSECURITY_DESCRIPTOR descriptor=nullptr;
    if(GetSecurityInfo(raw,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,
                       &current,nullptr,&descriptor)!=ERROR_SUCCESS)
        throw Error("Cannot read browser file permissions");
    std::unique_ptr<void,decltype(&LocalFree)> original(descriptor,LocalFree);
    if(!current)return;
    for(DWORD index=0;index<current->AceCount;++index){
        void* item=nullptr;
        if(!GetAce(current,index,&item))throw Error("Cannot read browser file ACL");
        auto* ace=static_cast<ACCESS_ALLOWED_ACE*>(item);
        if(ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE && !(ace->Header.AceFlags&INHERIT_ONLY_ACE)
           && EqualSid(capability,&ace->SidStart) && (ace->Mask&access)==access)return;
    }
    EXPLICIT_ACCESSW grant{};
    grant.grfAccessPermissions=access;
    grant.grfAccessMode=GRANT_ACCESS;
    grant.grfInheritance=NO_INHERITANCE;
    BuildTrusteeWithSidW(&grant.Trustee,capability);
    PACL updated=nullptr;
    if(SetEntriesInAclW(1,&grant,current,&updated)!=ERROR_SUCCESS)
        throw Error("Cannot prepare sandbox file permissions");
    std::unique_ptr<void,decltype(&LocalFree)> replacement(updated,LocalFree);
    if(SetSecurityInfo(raw,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION,nullptr,nullptr,
                       updated,nullptr)!=ERROR_SUCCESS)
        throw Error("Cannot grant Chromium access to the unpacked browser files");
}

void prepare(const fs::path& folder){
    SidList groups,caps;
    if(!DeriveCapabilitySidsFromName(L"lpacChromeInstallFiles",&groups.values,&groups.size,
                                     &caps.values,&caps.size) || caps.size!=1)
        throw Error("Windows could not resolve the Chromium installation capability");
    // Permit the loader to resolve its own directory without inheritance.
    allowRuntimeFile(folder,caps.values[0],FILE_GENERIC_READ|FILE_GENERIC_EXECUTE,true);
    for(auto name:{L"mybrowser.exe",L"mybrowser.dll",L"libcef.dll",L"chrome_elf.dll",
                   L"libEGL.dll",L"libGLESv2.dll",L"vk_swiftshader.dll",L"vulkan-1.dll"})
        allowRuntimeFile(folder/name,caps.values[0],FILE_GENERIC_READ|FILE_GENERIC_EXECUTE);
    for(auto name:{L"icudtl.dat",L"v8_context_snapshot.bin",L"resources.pak",
                   L"chrome_100_percent.pak",L"chrome_200_percent.pak",L"vk_swiftshader_icd.json"})
        allowRuntimeFile(folder/name,caps.values[0],FILE_GENERIC_READ);
}
}
