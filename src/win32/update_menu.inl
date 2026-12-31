bool automaticUpdates(){
    try{return read(root/L"automatic-updates.txt")=="enabled";}
    catch(const std::exception&){return false;}
}
void checkUpdates(bool automatic){
    auto exe=root.parent_path()/L"mb-update.exe";
    if(!fs::is_regular_file(exe)){
        if(!automatic)error("请使用包含更新程序的完整 Windows ZIP。");
        return;
    }
    wstring cmd=L"\""+exe.native()+(automatic?L"\" auto ":L"\" manual ")+std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW info{sizeof(info)};PROCESS_INFORMATION process{};
    if(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,exe.parent_path().c_str(),&info,&process)){
        CloseHandle(process.hThread);CloseHandle(process.hProcess);
    }else if(!automatic)error("无法启动更新程序。");
}
void toggleUpdates(){
    bool enable=!automaticUpdates();
    if(enable&&MessageBoxW(win,L"每次启动时连接本项目的 GitHub 正式发布页，自动下载新版并在正常退出后安装。是否启用？",
        L"自动更新",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    save(root/L"automatic-updates.txt",enable?"enabled":"disabled");
    if(enable)checkUpdates(true);
}
