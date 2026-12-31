HANDLE updateProcess{};
constexpr UINT_PTR UpdateTimer=22;
void checkUpdateResult(){
    if(!updateProcess||WaitForSingleObject(updateProcess,0)!=WAIT_OBJECT_0)return;
    KillTimer(win,UpdateTimer);
    DWORD result=1;
    GetExitCodeProcess(updateProcess,&result);
    CloseHandle(updateProcess);updateProcess=nullptr;
    if(quitting)return;
    note("");
    if(!result)return;
    wstring text=result==10?L"当前已是最新正式版。":result==11?L"已有更新正在进行，或目录不可写。":
        L"检查更新失败，请检查网络、目录权限和安装文件。错误码 "+std::to_wstring(result);
    MessageBoxW(win,text.c_str(),L"My Browser · 更新",MB_OK|(result==10?MB_ICONINFORMATION:MB_ICONWARNING));
}
bool automaticUpdates(){
    try{return read(root/L"automatic-updates.txt")=="enabled";}
    catch(const std::exception&){return false;}
}
void checkUpdates(bool automatic){
    if(updateProcess)return;
    auto exe=root.parent_path()/L"mb-update.exe";
    if(!fs::is_regular_file(exe)){
        if(!automatic)error("请使用包含更新程序的完整 Windows ZIP。");
        return;
    }
    wstring cmd=L"\""+exe.native()+(automatic?L"\" auto ":L"\" manual ")+std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW info{sizeof(info)};PROCESS_INFORMATION process{};
    if(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,exe.parent_path().c_str(),&info,&process)){
        CloseHandle(process.hThread);
        if(automatic)CloseHandle(process.hProcess);
        else{
            updateProcess=process.hProcess;
            SetTimer(win,UpdateTimer,200,nullptr);
            note("正在检查更新…");
        }
    }else if(!automatic)error("无法启动更新程序。");
}
void toggleUpdates(HWND parent=win){
    bool enable=!automaticUpdates();
    if(enable&&MessageBoxW(parent,L"每次启动时连接本项目的 GitHub 正式发布页，自动下载新版并在正常退出后安装。是否启用？",
        L"自动更新",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    save(root/L"automatic-updates.txt",enable?"enabled":"disabled");
    if(enable)checkUpdates(true);
}
