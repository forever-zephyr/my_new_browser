void saveDesktop(Desktop next){
    save(root/L"desktop.json",next.dump());
    bool changed=desktop.sleepMinutes!=next.sleepMinutes;
    desktop=std::move(next);
    if(changed)scheduleSleep(true);
}
struct SiteEditor {
    HWND h{};
    int index=-1;
    void readSelection(int n){
        bool valid=n>=0&&n<int(desktop.sites.size());
        index=valid?n:-1;
        SendDlgItemMessageW(h,IDC_SITES_LIST,LB_SETCURSEL,index,0);
        SetDlgItemTextW(h,IDC_SITES_NAME,valid?wide(desktop.sites[n].name).c_str():L"");
        SetDlgItemTextW(h,IDC_SITES_URL,valid?wide(desktop.sites[n].url).c_str():L"");
        EnableWindow(GetDlgItem(h,IDC_SITES_REMOVE),valid);
        EnableWindow(GetDlgItem(h,IDC_SITES_NEW),desktop.sites.size()<6);
    }
    void refresh(int n){
        SendDlgItemMessageW(h,IDC_SITES_LIST,LB_RESETCONTENT,0,0);
        for(auto& s:desktop.sites){
            auto line=wide(s.name+"    "+s.url);
            SendDlgItemMessageW(h,IDC_SITES_LIST,LB_ADDSTRING,0,(LPARAM)line.c_str());
        }
        readSelection(n);
    }
    void handle(int id,int change){
        if(id==IDCANCEL){EndDialog(h,IDCANCEL);return;}
        if(id==IDC_SITES_LIST&&change==LBN_SELCHANGE){
            readSelection(int(SendDlgItemMessageW(h,id,LB_GETCURSEL,0,0)));return;
        }
        if(id==IDC_SITES_NEW){readSelection(-1);SetFocus(GetDlgItem(h,IDC_SITES_NAME));return;}
        if(id!=IDOK&&id!=IDC_SITES_APPLY&&id!=IDC_SITES_REMOVE)return;
        Desktop next=desktop;
        if(id==IDOK){
            next.plain=IsDlgButtonChecked(h,IDC_SITES_PLAIN)==BST_CHECKED;
            next.showSites=IsDlgButtonChecked(h,IDC_SITES_SHOW)==BST_CHECKED;
            saveDesktop(std::move(next));EndDialog(h,IDOK);return;
        }
        if(id==IDC_SITES_REMOVE){
            if(index<0||index>=int(next.sites.size()))return;
            next.sites.erase(next.sites.begin()+index);
            saveDesktop(std::move(next));refresh(-1);return;
        }
        auto name=utf8(value(GetDlgItem(h,IDC_SITES_NAME)));
        auto url=address(utf8(value(GetDlgItem(h,IDC_SITES_URL))));
        auto raw=utf8(value(GetDlgItem(h,IDC_SITES_URL)));
        if(name.empty()||(!is_url(raw)&&url!="https://"+raw&&url!="http://"+raw))
            throw Error("请填写名称和 HTTP 或 HTTPS 网址");
        int target=index<0?int(next.sites.size()):index;
        if(index<0)next.sites.push_back({name,url});
        else next.sites.at(index)={name,url};
        saveDesktop(std::move(next));refresh(target);
    }
    static INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<SiteEditor*>(l);
            self->h=h;SetWindowLongPtrW(h,DWLP_USER,l);
            SendDlgItemMessageW(h,IDC_SITES_NAME,EM_SETLIMITTEXT,32,0);
            SendDlgItemMessageW(h,IDC_SITES_URL,EM_SETLIMITTEXT,8192,0);
            CheckDlgButton(h,IDC_SITES_SHOW,desktop.showSites?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(h,IDC_SITES_PLAIN,desktop.plain?BST_CHECKED:BST_UNCHECKED);
            self->refresh(desktop.sites.size()==6?0:-1);return TRUE;
        }
        auto self=reinterpret_cast<SiteEditor*>(GetWindowLongPtrW(h,DWLP_USER));
        if(m==WM_COMMAND&&self){self->handle(LOWORD(w),HIWORD(w));return TRUE;}
        if(m==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        return FALSE;
    }catch(const std::exception& e){MessageBoxW(h,wide(e.what()).c_str(),L"无法保存",MB_ICONWARNING);return TRUE;}
    void show(){
        DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_SITES),
                        win,proc,reinterpret_cast<LPARAM>(this));
        layout();
    }
};
