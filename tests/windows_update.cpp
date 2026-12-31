#define MB_UPDATE_TEST
#include "../src/win32/update.cpp"
#include <iostream>
using namespace mb;
using namespace mb::update;
template<class F> void reject(F fn){
    try{fn();}catch(const std::exception&){return;}
    throw Error("Unexpected update acceptance");
}
int wmain(int argc,wchar_t** argv)try{
    require(argc==5);
    fs::path root=argv[1],archive=argv[2];
    string flavor=utf8(argv[3]),scenario=utf8(argv[4]);
    auto from="v1.0.0",to="v1.0.1";
    auto name="mybrowser-windows-"+flavor+"-x64";
    auto stage=root/L"staging";
    auto backup=root/L"backup";
    require(fs::create_directory(stage));
    auto patch=name+"-from-"+from+".zip";
    json row={{"name",patch},{"digest","sha256:"+sha(archive)},{"size",fs::file_size(archive)},
        {"browser_download_url","https://github.com/"+string(repository)+"/releases/download/"+to+"/"+patch}};
    json release={{"tag_name",to},{"draft",false},{"prerelease",false},{"assets",json::array({row})}};
    auto match=asset(release,flavor,from);
    require(match.digest==sha(archive));
    reject([&]{asset(release,flavor,to);});
    reject([&]{semver("v1.2.3-preview");});
    release["assets"][0]["browser_download_url"]="https://example.org/untrusted";
    reject([&]{asset(release,flavor,from);});
    auto original=read(root/"BUILDINFO.json");
    auto unsafe=json::parse(original);
    unsafe["sha256"]["data/secret"]=string(64,'a');
    reject([&]{files(unsafe,flavor,from);});
    unsafe=json::parse(original);
    unsafe["sha256"]["licenses/../../escape"]=string(64,'a');
    reject([&]{files(unsafe,flavor,from);});
    unpack(archive,stage);
    auto install=[&]{apply(root,stage/name,backup,flavor,from,to);};
    if(scenario=="locked"){
        HANDLE lock=CreateFileW((root/"mybrowser.exe").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        require(lock!=INVALID_HANDLE_VALUE);
        reject(install);
        CloseHandle(lock);
        require(fs::exists(backup)&&read(root/"BUILDINFO.json")==original);
    }else if(scenario=="corrupt"){
        save(stage/name/"mybrowser.exe","corrupt");
        reject(install);require(!fs::exists(backup));
    }else{
        install();
        require(read(backup/"BUILDINFO.json")==original);
    }
    std::cout<<"Native update "<<scenario<<" passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<" error "<<GetLastError()<<"\n";return 1;}
