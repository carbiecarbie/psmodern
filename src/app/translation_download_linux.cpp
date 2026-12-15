// SPDX-License-Identifier: GPL-3.0-or-later
// Linux transport for the SMS Power! download: the system libcurl, loaded when
// the player asks for the download rather than linked. Distributions version
// libcurl's symbols differently (Debian's CURL_OPENSSL_4, none on Fedora), so
// a linked build only starts where it was built; a loaded one runs anywhere
// that has libcurl.so.4, and the game still starts where it is missing.
#include "app/translation_download.h"
#include <dlfcn.h>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>

namespace psmodern::app {
namespace {
// The few stable libcurl entry points used here, declared by value so no
// libcurl headers are needed. Values from curl.h, unchanged since 7.x.
using Curl=void;
using CurlCode=int;
using CurlOption=int;
constexpr CurlOption opt_long=0, opt_object=10000, opt_function=20000;
constexpr CurlOption CURLOPT_WRITEDATA_=opt_object+1, CURLOPT_URL_=opt_object+2,
    CURLOPT_LOW_SPEED_LIMIT_=opt_long+19, CURLOPT_LOW_SPEED_TIME_=opt_long+20, CURLOPT_FAILONERROR_=opt_long+45,
    CURLOPT_NOPROGRESS_=opt_long+43, CURLOPT_FOLLOWLOCATION_=opt_long+52, CURLOPT_TIMEOUT_=opt_long+13,
    CURLOPT_WRITEFUNCTION_=opt_function+11, CURLOPT_CONNECTTIMEOUT_=opt_long+78, CURLOPT_NOSIGNAL_=opt_long+99,
    CURLOPT_XFERINFOFUNCTION_=opt_function+219, CURLOPT_XFERINFODATA_=opt_object+57;
constexpr int CURLINFO_RESPONSE_CODE_=0x200000+2;
constexpr long CURL_GLOBAL_DEFAULT_=3;

struct Library {
    void* handle=nullptr;
    CurlCode (*global_init)(long)=nullptr;
    Curl* (*easy_init)()=nullptr;
    void (*easy_cleanup)(Curl*)=nullptr;
    CurlCode (*easy_setopt)(Curl*,CurlOption,...)=nullptr;
    CurlCode (*easy_perform)(Curl*)=nullptr;
    CurlCode (*easy_getinfo)(Curl*,int,...)=nullptr;
    const char* (*easy_strerror)(CurlCode)=nullptr;
    std::string error;
};
const Library& library() {
    static Library loaded;
    static std::once_flag once;
    std::call_once(once,[] {
        for (const char* name:{"libcurl.so.4","libcurl-gnutls.so.4","libcurl.so"})
            if ((loaded.handle=dlopen(name,RTLD_NOW|RTLD_LOCAL))) break;
        if (!loaded.handle) { loaded.error="The download needs libcurl, which is not installed."; return; }
        auto find=[](auto& function,const char* symbol) {
            function=reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(loaded.handle,symbol));
            return function!=nullptr;
        };
        if (!find(loaded.global_init,"curl_global_init") || !find(loaded.easy_init,"curl_easy_init") ||
            !find(loaded.easy_cleanup,"curl_easy_cleanup") || !find(loaded.easy_setopt,"curl_easy_setopt") ||
            !find(loaded.easy_perform,"curl_easy_perform") || !find(loaded.easy_getinfo,"curl_easy_getinfo") ||
            !find(loaded.easy_strerror,"curl_easy_strerror")) {
            loaded.error="The installed libcurl is incomplete.";
            return;
        }
        if (loaded.global_init(CURL_GLOBAL_DEFAULT_)!=0) loaded.error="Cannot initialize libcurl.";
    });
    if (!loaded.error.empty()) throw std::runtime_error(loaded.error);
    return loaded;
}
size_t receive(char* data,size_t size,size_t count,void* state) {
    auto& download=*static_cast<TranslationDownload*>(state);
    try {
        download.append({reinterpret_cast<const unsigned char*>(data),size*count});
        return size*count;
    } catch (...) { return 0; } // Abort the transfer without unwinding through libcurl.
}
int progress(void* state,long long,long long,long long,long long) {
    return static_cast<TranslationDownload*>(state)->stopped() ? 1 : 0;
}
}
void fetch_translation(TranslationDownload& download) {
    const auto& curl=library();
    std::unique_ptr<Curl,void(*)(Curl*)> request(curl.easy_init(),curl.easy_cleanup);
    if (!request) throw std::runtime_error("Cannot open translation HTTPS session.");
    auto check=[](CurlCode code) { if (code!=0) throw std::runtime_error("Cannot configure translation HTTPS request."); };
    check(curl.easy_setopt(request.get(),CURLOPT_URL_,translation_source_url));
    check(curl.easy_setopt(request.get(),CURLOPT_NOSIGNAL_,1L));
    check(curl.easy_setopt(request.get(),CURLOPT_CONNECTTIMEOUT_,10L));
    check(curl.easy_setopt(request.get(),CURLOPT_TIMEOUT_,180L));
    check(curl.easy_setopt(request.get(),CURLOPT_LOW_SPEED_LIMIT_,1L));
    check(curl.easy_setopt(request.get(),CURLOPT_LOW_SPEED_TIME_,10L));
    check(curl.easy_setopt(request.get(),CURLOPT_FAILONERROR_,1L));
    check(curl.easy_setopt(request.get(),CURLOPT_FOLLOWLOCATION_,0L));
    check(curl.easy_setopt(request.get(),CURLOPT_WRITEFUNCTION_,&receive));
    check(curl.easy_setopt(request.get(),CURLOPT_WRITEDATA_,static_cast<void*>(&download)));
    check(curl.easy_setopt(request.get(),CURLOPT_XFERINFOFUNCTION_,&progress));
    check(curl.easy_setopt(request.get(),CURLOPT_XFERINFODATA_,static_cast<void*>(&download)));
    check(curl.easy_setopt(request.get(),CURLOPT_NOPROGRESS_,0L));
    const auto result=curl.easy_perform(request.get());
    if (result!=0) throw std::runtime_error(curl.easy_strerror(result));
    long status=0;
    curl.easy_getinfo(request.get(),CURLINFO_RESPONSE_CODE_,&status);
    if (status!=200) throw std::runtime_error("Translation download returned HTTP "+std::to_string(status));
}
}
