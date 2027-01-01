// Backups contain data only. Never restore executable paths or extension approvals.
struct ImportPreview {
    const Profile& source;
    bool full;
    static INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto& self=*reinterpret_cast<ImportPreview*>(l);
            const auto& incoming=self.source;
            const auto& list=incoming.config.bookmarks;
            auto duplicates=std::count_if(list.begin(),list.end(),[](const string& url){
                return std::find(config.bookmarks.begin(),config.bookmarks.end(),url)!=config.bookmarks.end();
            });
            auto title=wstring(self.full?L"桌面备份":L"跨端配置")+L"    ·    "+
                std::to_wstring(list.size())+L" 个书签，可新增 "+std::to_wstring(list.size()-duplicates)+L" 个";
            SetDlgItemTextW(h,IDC_MIG_DESCRIPTION,title.c_str());
            SendDlgItemMessageW(h,IDC_MIG_DESCRIPTION,WM_SETFONT,(WPARAM)searchFont,TRUE);
            wstring details=L"本机有 "+std::to_wstring(config.bookmarks.size())+L" 个书签。";
            if(self.full)details+=L"备份含 "+std::to_wstring(incoming.desktop.sites.size())+
                L" 个常用网站、"+std::to_wstring(incoming.desktop.protectedSites.size())+L" 个受保护站点。";
            details+=L"\r\n缩放 "+std::to_wstring(incoming.config.zoom)+L"%    JavaScript "+
                (incoming.config.javascript?L"开启":L"关闭");
            if(self.full)details+=wstring(L"    ")+(incoming.dark?L"深色":L"浅色")+
                (incoming.homeOnStart?L"    启动时打开首页":L"    启动时打开新标签页");
            details+=L"\r\n首页  "+wide(incoming.config.home);
            SetDlgItemTextW(h,IDC_MIG_DETAILS,details.c_str());
            CheckDlgButton(h,IDC_MIG_MERGE,BST_CHECKED);
            HIGHCONTRASTW hc{sizeof(hc)};
            if(!(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON))){
                SetWindowLongPtrW(h,DWLP_USER,1);
                for(int id:{IDC_MIG_MERGE,IDC_MIG_REPLACE,IDOK,IDCANCEL})
                    SetWindowSubclass(GetDlgItem(h,id),PreferenceCenter::buttonProc,1,0);
            }
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(m==WM_CTLCOLORDLG||m==WM_CTLCOLORSTATIC){
            if(!GetWindowLongPtrW(h,DWLP_USER))return FALSE;
            auto dc=reinterpret_cast<HDC>(w);
            SetTextColor(dc,ink);SetBkColor(dc,white);SetDCBrushColor(dc,white);
            return (INT_PTR)GetStockObject(DC_BRUSH);
        }
        if(m==WM_COMMAND&&LOWORD(w)==IDOK){
            EndDialog(h,IsDlgButtonChecked(h,IDC_MIG_REPLACE)==BST_CHECKED?IDC_MIG_REPLACE:IDC_MIG_MERGE);
            return TRUE;
        }
        if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(w)==IDCANCEL)){EndDialog(h,0);return TRUE;}
        return FALSE;
    }catch(...){EndDialog(h,-1);return TRUE;}
    INT_PTR show(){
        return DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_MIGRATION),
                               win,proc,reinterpret_cast<LPARAM>(this));
    }
};

void importExport(int command)try{
    bool full=command==RestoreProfile||command==BackupProfile;
    bool importing=command==Import||command==RestoreProfile;
    wchar_t name[4096]{};
    if(!importing)wcscpy_s(name,full?L"mybrowser-desktop.json":L"mybrowser.json");
    OPENFILENAMEW dlg{sizeof(dlg)};
    dlg.hwndOwner=win;dlg.lpstrFile=name;dlg.nMaxFile=4096;
    dlg.lpstrTitle=full?(importing?L"选择桌面备份":L"备份桌面配置"):
                        (importing?L"选择跨端配置":L"导出跨端配置");
    dlg.lpstrDefExt=L"json";dlg.lpstrFilter=L"JSON\0*.json\0\0";
    dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT|OFN_EXPLORER|
              (importing?OFN_FILEMUSTEXIST:OFN_OVERWRITEPROMPT);
    if(!(importing?GetOpenFileNameW(&dlg):GetSaveFileNameW(&dlg))){
        if(CommDlgExtendedError())throw Error("无法打开文件选择器。");
        return;
    }
    if(syncing||quitting)return;
    if(!importing){
        auto parent=fs::weakly_canonical(fs::path(name).parent_path());
        auto data=fs::weakly_canonical(root);
        for(auto dir=parent;!dir.empty();dir=dir.parent_path()){
            if(_wcsicmp(dir.c_str(),data.c_str())==0)throw Error("请将备份保存到浏览器 data 目录以外。");
            if(dir==dir.parent_path())break;
        }
        save(name,full?Profile{config,desktop,dark,startAtHome()}.dump():config.dump());
        note(full?"已备份桌面配置":"已导出跨端配置");return;
    }
    Profile incoming;
    if(full)incoming=Profile::loadBackup(name);
    else incoming.config=Config::parse(read(name));
    auto choice=ImportPreview{incoming,full}.show();
    if(choice<0)throw Error("无法显示导入预览。");
    if(!choice||quitting||syncing)return;
    bool merge=choice==IDC_MIG_MERGE;
    Profile next{config,desktop,dark,startAtHome()};
    size_t count=0;
    if(merge){
        count=next.mergeBookmarks(incoming);
        if(!count){note("没有新书签，本机配置保持不变");return;}
    }else if(full)next=std::move(incoming);
    else{
        next.config=std::move(incoming.config);
        const auto& urls=next.config.bookmarks;
        std::erase_if(next.desktop.folders,[&](const auto& entry){
            return std::find(urls.begin(),urls.end(),entry.first)==urls.end();
        });
    }
    next.apply(root,snapshotActivity(),merge||!full);
    config=std::move(next.config);
    desktop=std::move(next.desktop);
    if(!merge&&full){
        activity.startup=next.homeOnStart?Activity::Startup::Home:Activity::Startup::Local;
        theme(next.dark);
    }
    buildBookmarks();layout();updateBar();
    note(merge?"已新增 "+std::to_string(count)+" 个书签":"已导入配置，重启后全部生效");
}catch(const std::exception& e){
    MessageBoxW(win,wide(e.what()).c_str(),L"配置迁移失败",MB_ICONWARNING);
}
