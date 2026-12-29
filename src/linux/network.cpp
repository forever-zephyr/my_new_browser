#include "browser.hpp"
#include <curl/curl.h>
#include <memory>
#include <cstring>
#include <strings.h>
namespace mb {
struct Sink { Response result; size_t limit; };
static size_t receive(char* p,size_t n,size_t count,void* data) {
    auto& x=*static_cast<Sink*>(data);
    size_t bytes=n*count;
    if(bytes>x.limit-x.result.body.size()) return 0;
    x.result.body.append(p,bytes);
    return bytes;
}
static size_t header(char* p,size_t n,size_t count,void* data) {
    size_t bytes=n*count;
    if(bytes>5 && !strncasecmp(p,"etag:",5)) {
        string tag(p+5,bytes-5);
        tag.erase(0,tag.find_first_not_of(" \t"));
        tag.erase(tag.find_last_not_of(" \r\n\t")+1);
        static_cast<Sink*>(data)->result.etag=tag;
    }
    return bytes;
}
Response transfer(const Request& r){
    if(!is_url(r.url)) throw Error("Invalid address");
    static const int init=curl_global_init(CURL_GLOBAL_DEFAULT);
    if(init) throw Error("Network initialization failed");
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> handle(curl_easy_init(),curl_easy_cleanup);
    auto c=handle.get();
    if(!c) throw Error("Cannot open connection");
    Sink sink{{},r.dav?config_limit:page_limit};
    curl_easy_setopt(c,CURLOPT_URL,r.url.c_str());
    curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,r.dav?"https":"http,https");
    curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS_STR,"http,https");
    curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,r.dav?0L:1L);
    curl_easy_setopt(c,CURLOPT_MAXREDIRS,8L);
    curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,10L);
    curl_easy_setopt(c,CURLOPT_TIMEOUT,35L);
    curl_easy_setopt(c,CURLOPT_USERAGENT,"MyNewBrowser/" MB_VERSION);
    curl_easy_setopt(c,CURLOPT_ACCEPT_ENCODING,r.dav?"identity":"");
    curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);
    curl_easy_setopt(c,CURLOPT_WRITEDATA,&sink);
    curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,header);
    curl_easy_setopt(c,CURLOPT_HEADERDATA,&sink);
    if(r.dav && !r.auth.user.empty()){
        curl_easy_setopt(c,CURLOPT_USERNAME,r.auth.user.c_str());
        curl_easy_setopt(c,CURLOPT_PASSWORD,r.auth.pass.c_str());
    }
    curl_slist* list=nullptr;
    if(r.put) {
        list=curl_slist_append(list,r.condition.c_str());
        list=curl_slist_append(list,"Content-Type: application/json");
        curl_easy_setopt(c,CURLOPT_HTTPHEADER,list);
        curl_easy_setopt(c,CURLOPT_CUSTOMREQUEST,"PUT");
        curl_easy_setopt(c,CURLOPT_POSTFIELDS,r.body.c_str());
        curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE,long(r.body.size()));
    }
    auto code=curl_easy_perform(c);
    curl_slist_free_all(list);
    if(code!=CURLE_OK) throw Error(curl_easy_strerror(code));
    long status=0;
    char* effective=nullptr;
    curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);
    curl_easy_getinfo(c,CURLINFO_EFFECTIVE_URL,&effective);
    sink.result.code=int(status);
    sink.result.url=effective?effective:r.url.c_str();
    return sink.result;
}
}
