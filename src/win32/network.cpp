#include "win.hpp"
#include <winhttp.h>
#include <wincrypt.h>
#include <memory>
#pragma comment(lib,"crypt32.lib")
namespace mb {
struct Closer { void operator()(void* h)const {WinHttpCloseHandle(h);} };
using Handle=std::unique_ptr<void,Closer>;
static void check(BOOL ok){if(!ok) throw Error("WinHTTP error "+std::to_string(GetLastError()));}
Response transfer(const Request& r){
    if(!is_url(r.url)) throw Error("Invalid URL");
    auto url=wide(r.url.substr(0,r.url.find('#')));
    URL_COMPONENTS parts{sizeof(URL_COMPONENTS)};
    parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=DWORD(-1);
    check(WinHttpCrackUrl(url.c_str(),0,0,&parts));
    bool tls=parts.nScheme==INTERNET_SCHEME_HTTPS;
    if(!tls&&r.dav) throw Error("HTTPS required");
    wstring host(parts.lpszHostName,parts.dwHostNameLength);
    wstring path=parts.dwUrlPathLength?wstring(parts.lpszUrlPath,parts.dwUrlPathLength):L"/";
    if(parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
    Handle session(WinHttpOpen(L"My New Browser",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0));
    check(bool(session));
    check(WinHttpSetTimeouts(session.get(),10000,10000,15000,20000));
    Handle conn(WinHttpConnect(session.get(),host.c_str(),parts.nPort,0));
    check(bool(conn));
    Handle req(WinHttpOpenRequest(conn.get(),r.put?L"PUT":L"GET",path.c_str(),nullptr,nullptr,nullptr,tls?WINHTTP_FLAG_SECURE:0));
    check(bool(req));
    wstring headers;
    if(r.dav){
        DWORD disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
        check(WinHttpSetOption(req.get(),WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable)));
        if(!r.auth.user.empty()){
            auto data=r.auth.user+":"+r.auth.pass;
            DWORD len=0,flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
            auto bytes=reinterpret_cast<const BYTE*>(data.data());
            check(CryptBinaryToStringW(bytes,DWORD(data.size()),flags,nullptr,&len));
            wstring enc(len,0);
            check(CryptBinaryToStringW(bytes,DWORD(data.size()),flags,enc.data(),&len));
            headers=L"Authorization: Basic "+wstring(enc.c_str())+L"\r\n";
        }
        if(r.put) headers+=wide(r.condition)+L"\r\nContent-Type: application/json\r\n";
    }
    DWORD bytes=DWORD(r.body.size());
    check(WinHttpSendRequest(req.get(),headers.empty()?nullptr:headers.c_str(),DWORD(headers.size()),
        bytes?const_cast<char*>(r.body.data()):nullptr,bytes,bytes,0));
    check(WinHttpReceiveResponse(req.get(),nullptr));
    DWORD status=0,n=sizeof(status);
    check(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&n,nullptr));
    Response result{int(status),{},{},r.url};
    wchar_t buf[8193]={};
    n=sizeof(buf);
    if(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_CUSTOM,L"ETag",buf,&n,nullptr)) result.etag=utf8(buf);
    n=sizeof(buf);
    if(WinHttpQueryOption(req.get(),WINHTTP_OPTION_URL,buf,&n)) result.url=utf8(buf);
    char block[16384];
    do{
        check(WinHttpReadData(req.get(),block,sizeof(block),&n));
        if(result.body.size()+n>(r.dav?config_limit:page_limit)) throw Error("Response too large");
        result.body.append(block,n);
    }while(n);
    return result;
}
}
