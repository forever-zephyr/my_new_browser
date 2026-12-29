#include "browser.hpp"
#include <jni.h>
namespace {
using namespace mb;
string take(JNIEnv* e,jbyteArray a){
    if(!a)return {};
    auto n=e->GetArrayLength(a);
    if(size_t(n)>config_limit)throw Error("Input too large");
    string s(n,'\0');
    e->GetByteArrayRegion(a,0,n,reinterpret_cast<jbyte*>(s.data()));
    return s;
}
string execute(int op,const string& a,const string& b,const string& c){
    switch(op){
    case 0:return version();
    case 1:return Config{}.dump();
    case 2:return Config::parse(a).dump();
    case 3:return address(a);
    case 4:{auto config=Config::parse(a);config.toggle(b);return config.dump();}
    case 5:case 6:case 7:{
        auto d=decide(op==5?"sync":op==6?"pull":"push",a,b,c);
        return d.action+"\n"+d.value;
    }
    case 8:
        if(!is_url(a)||a.rfind("https://",0)!=0||a.find_first_of("?#")!=string::npos)
            throw Error("Invalid WebDAV HTTPS file URL");
        return a;
    default:throw Error("Unknown command");
    }
}
}
extern "C" JNIEXPORT jbyteArray JNICALL
Java_org_mybrowser_app_MainActivity_request(JNIEnv* env,jclass,jint op,jbyteArray a,jbyteArray b,jbyteArray c){
    try{
        auto s=execute(op,take(env,a),take(env,b),take(env,c));
        auto result=env->NewByteArray(jsize(s.size()));
        if(result) env->SetByteArrayRegion(result,0,jsize(s.size()),reinterpret_cast<const jbyte*>(s.data()));
        return result;
    }catch(const std::exception& ex){
        env->ThrowNew(env->FindClass("java/lang/IllegalArgumentException"),ex.what());
        return nullptr;
    }
}
