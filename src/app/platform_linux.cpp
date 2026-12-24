// SPDX-License-Identifier: GPL-3.0-or-later
// Linux host: saves under $XDG_CONFIG_HOME/PSModern (~/.config/PSModern), the
// desktop's own file dialog through zenity (GNOME and most others) or kdialog
// (KDE), xdg-open for the save folder, and diagnostics in
// $XDG_STATE_HOME/PSModern/PSModern.log when started from a desktop launcher.
#include "app/platform.h"
#include "app/localization.h"
#include <SDL.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <signal.h>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace psmodern::app {
namespace {
std::optional<std::filesystem::path> absolute_env(const char* name) {
    const char* value=std::getenv(name);
    if (!value || !*value) return {};
    std::filesystem::path folder(value);
    // The XDG base directory specification says relative values are invalid
    // and must be ignored.
    if (!folder.is_absolute()) return {};
    return folder;
}
std::filesystem::path home() {
    const auto folder=absolute_env("HOME");
    if (!folder) throw std::runtime_error("Cannot resolve $HOME for saves.");
    return *folder;
}
bool on_path(const char* program) {
    const char* path=std::getenv("PATH");
    if (!path) return false;
    std::string_view rest(path);
    while (true) {
        const auto colon=rest.find(':');
        const auto dir=rest.substr(0,colon);
        if (!dir.empty()) {
            const auto candidate=std::filesystem::path(dir)/program;
            if (access(candidate.c_str(),X_OK)==0) return true;
        }
        if (colon==std::string_view::npos) return false;
        rest.remove_prefix(colon+1);
    }
}
// Helpers run with the desktop's own libraries: an AppImage runtime may have
// pointed the loader at its bundled ones, which do not belong to them.
void scrub_child_environment() {
    if (!std::getenv("APPIMAGE")) return;
    for (const char* name:{"LD_LIBRARY_PATH","LD_PRELOAD","PYTHONHOME","PYTHONPATH","GDK_PIXBUF_MODULE_FILE","GIO_MODULE_DIR","GTK_PATH","QT_PLUGIN_PATH"})
        unsetenv(name);
}
struct ChildResult { bool started=false; int status=-1; std::string output; };
// Runs a dialog program and returns its standard output. SDL's events keep
// being pumped so the compositor does not mark the game window as hung; the
// input gathered meanwhile is dropped so it does not reach the start screen.
ChildResult run_dialog(const std::vector<std::string>& words) {
    ChildResult result;
    int out[2], failed[2];
    if (pipe2(out,O_CLOEXEC)!=0) throw std::system_error(errno,std::generic_category(),"Creating dialog pipe");
    if (pipe2(failed,O_CLOEXEC)!=0) { close(out[0]); close(out[1]); throw std::system_error(errno,std::generic_category(),"Creating dialog pipe"); }
    std::vector<char*> argv;
    for (const auto& word:words) argv.push_back(const_cast<char*>(word.c_str()));
    argv.push_back(nullptr);
    const pid_t child=fork();
    if (child<0) {
        for (int fd:{out[0],out[1],failed[0],failed[1]}) close(fd);
        throw std::system_error(errno,std::generic_category(),"Starting the file dialog");
    }
    if (child==0) {
        dup2(out[1],STDOUT_FILENO);
        scrub_child_environment();
        execvp(argv[0],argv.data());
        const int error=errno;
        [[maybe_unused]] auto written=write(failed[1],&error,sizeof error);
        _exit(127);
    }
    close(out[1]); close(failed[1]);
    int exec_error=0;
    result.started=read(failed[0],&exec_error,sizeof exec_error)!=static_cast<ssize_t>(sizeof exec_error);
    close(failed[0]);
    fcntl(out[0],F_SETFL,fcntl(out[0],F_GETFL)|O_NONBLOCK);
    char buffer[4096];
    auto drain=[&] {
        ssize_t n;
        while ((n=read(out[0],buffer,sizeof buffer))>0) result.output.append(buffer,static_cast<std::size_t>(n));
    };
    while (true) {
        drain();
        int status=0;
        const pid_t done=waitpid(child,&status,WNOHANG);
        if (done==child) { result.status=status; break; }
        if (done<0 && errno!=EINTR) break;
        if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_PumpEvents();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    drain();
    close(out[0]);
    if (SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_PumpEvents();
        // Input only: a controller connected meanwhile must still be announced.
        SDL_FlushEvents(SDL_KEYDOWN,SDL_JOYBUTTONUP);
        SDL_FlushEvents(SDL_CONTROLLERAXISMOTION,SDL_CONTROLLERBUTTONUP);
        SDL_FlushEvents(SDL_FINGERDOWN,SDL_MULTIGESTURE);
    }
    return result;
}
std::optional<std::filesystem::path> pick_file(SDL_Window* owner,Language language,bool translation) {
    const auto title=std::string(translation ? std::string_view("SMS Power! v2.6.1 / v2.7 - Source code (zip)") : ui_text(UiText::rom_dialog_title,language));
    const bool portuguese=language==Language::portuguese;
    const std::string label=translation ? "SMS Power! v2.6.1 / v2.7 (*.zip)" : portuguese ? "ROM de Master System (*.sms)" : "Master System ROM (*.sms)";
    const std::string patterns=translation ? "*.zip *.ZIP" : "*.sms *.SMS";
    const std::string everything=portuguese ? "Todos os arquivos" : "All files";
    // KDE first when it is the running desktop, otherwise zenity first.
    const char* desktop=std::getenv("XDG_CURRENT_DESKTOP");
    const bool kde=desktop && std::strstr(desktop,"KDE");
    std::vector<std::vector<std::string>> candidates;
    const std::vector<std::string> zenity{"zenity","--file-selection","--title="+title,
        "--file-filter="+label+" | "+patterns,"--file-filter="+everything+" | *"};
    std::vector<std::string> kdialog{"kdialog","--title",title,"--getopenfilename",home().string(),
        patterns+"|"+label};
    if (!translation) kdialog.back()+="\n*|"+everything;
    if (kde) { candidates.push_back(kdialog); candidates.push_back(zenity); }
    else { candidates.push_back(zenity); candidates.push_back(kdialog); }

    const bool fullscreen=owner && (SDL_GetWindowFlags(owner)&SDL_WINDOW_FULLSCREEN_DESKTOP)==SDL_WINDOW_FULLSCREEN_DESKTOP;
    std::optional<ChildResult> shown;
    for (const auto& words:candidates) {
        if (!on_path(words[0].c_str())) continue;
        if (fullscreen && !shown) SDL_SetWindowFullscreen(owner,0);
        auto result=run_dialog(words);
        if (!result.started) continue;
        shown=std::move(result);
        break;
    }
    if (fullscreen && shown && SDL_SetWindowFullscreen(owner,SDL_WINDOW_FULLSCREEN_DESKTOP)!=0)
        std::cerr<<"Cannot restore fullscreen: "<<SDL_GetError()<<'\n';
    if (owner && shown) SDL_RaiseWindow(owner);
    if (!shown) throw std::runtime_error(translation ?
        "No file dialog found: install zenity or kdialog, or use Download and install." :
        "No file dialog found: install zenity or kdialog, or run psmodern <rom-path>.");
    // Both programs exit 0 with the path, 1 when cancelled.
    if (!WIFEXITED(shown->status) || WEXITSTATUS(shown->status)!=0) return {};
    auto& text=shown->output;
    while (!text.empty() && (text.back()=='\n' || text.back()=='\r')) text.pop_back();
    if (text.empty()) return {};
    return std::filesystem::path(text);
}
}

std::filesystem::path production_save_folder() {
    // The tests isolate the save folder by setting %APPDATA%, as on Windows
    // and macOS; an absolute APPDATA therefore wins here too.
    if (const char* appdata=std::getenv("APPDATA"); appdata && *appdata) {
        const std::filesystem::path folder(appdata);
        if (!folder.is_absolute()) throw std::runtime_error("%APPDATA% must be an absolute folder.");
        return folder/"PSModern";
    }
    if (const auto config=absolute_env("XDG_CONFIG_HOME")) return *config/"PSModern";
    return home()/".config"/"PSModern";
}
// argv is already UTF-8 on Linux desktops.
std::vector<std::string> utf8_arguments(int argc,char** argv) { return {argv,argv+argc}; }
// Started from a terminal, or redirected by a test, the streams already lead
// somewhere and are kept. Started from a desktop launcher they often lead to
// /dev/null; the diagnostics then go to $XDG_STATE_HOME/PSModern/PSModern.log
// (~/.local/state, replaced each launch).
void attach_parent_console() {
    auto discarded=[](int fd) {
        struct stat stream{},null{};
        return fstat(fd,&stream)!=0 || (stat("/dev/null",&null)==0 && stream.st_dev==null.st_dev && stream.st_ino==null.st_ino);
    };
    if (!discarded(STDERR_FILENO)) return;
    std::filesystem::path folder;
    if (const auto state=absolute_env("XDG_STATE_HOME")) folder=*state/"PSModern";
    else if (const auto user=absolute_env("HOME")) folder=*user/".local"/"state"/"PSModern";
    else return;
    std::error_code error;
    std::filesystem::create_directories(folder,error);
    if (!std::freopen((folder/"PSModern.log").c_str(),"w",stderr)) return;
    std::setvbuf(stderr,nullptr,_IONBF,0);
    std::cerr.clear();
    if (discarded(STDOUT_FILENO)) { dup2(STDERR_FILENO,STDOUT_FILENO); std::cout.clear(); }
}
std::optional<std::filesystem::path> pick_translation_file(SDL_Window* owner,Language language) {
    return pick_file(owner,language,true);
}
std::optional<std::filesystem::path> pick_rom_file(SDL_Window* owner,Language language) {
    return pick_file(owner,language,false);
}
void open_folder(const std::filesystem::path& folder) {
    std::filesystem::create_directories(folder);
    if (!on_path("xdg-open")) throw std::runtime_error("Cannot open the folder: xdg-open is not installed.");
    // Some file managers keep xdg-open waiting until they close; a detached
    // grandchild runs it so the game never waits. A close-on-exec pipe reports
    // whether it started.
    int failed[2];
    if (pipe2(failed,O_CLOEXEC)!=0) throw std::system_error(errno,std::generic_category(),"Opening the folder");
    const std::string target=folder.string();
    const pid_t child=fork();
    if (child<0) { close(failed[0]); close(failed[1]); throw std::system_error(errno,std::generic_category(),"Opening the folder"); }
    if (child==0) {
        setsid();
        if (fork()!=0) _exit(0);
        const int null=open("/dev/null",O_RDWR);
        if (null>=0) { dup2(null,STDIN_FILENO); dup2(null,STDOUT_FILENO); dup2(null,STDERR_FILENO); }
        scrub_child_environment();
        execlp("xdg-open","xdg-open",target.c_str(),static_cast<char*>(nullptr));
        const int error=errno;
        [[maybe_unused]] auto written=write(failed[1],&error,sizeof error);
        _exit(127);
    }
    close(failed[1]);
    int exec_error=0;
    const bool not_started=read(failed[0],&exec_error,sizeof exec_error)==static_cast<ssize_t>(sizeof exec_error);
    close(failed[0]);
    int status=0;
    while (waitpid(child,&status,0)<0 && errno==EINTR) {}
    if (not_started) throw std::system_error(exec_error,std::generic_category(),"Cannot open the folder");
}
}
