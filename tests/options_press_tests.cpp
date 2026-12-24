// SPDX-License-Identifier: GPL-3.0-or-later
// One Options press opens Options while the party stands still, on whatever
// frame of the walking pass it lands. A full party's drawing often ends the
// frame outside the walking wait. The walk checks the other side: an accepted
// press opens at once in the same place or never, whatever scene comes next.
#include "app/frame_driver.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include "temporary_cleanup.h"
using namespace psmodern;
namespace {
void check(bool ok,const std::string& why) { if (!ok) throw std::runtime_error(why); }
// Every frame outside a press's own goes through here: Options must stay shut.
void run(app::FrameDriver& d,const FrameInput& input) { d.run(input);check(!d.menu_active(),"Options opened without a press"); }
void idle(app::FrameDriver& d,unsigned frames) { for (unsigned i=0;i<frames;++i) run(d,{}); }
void tap(app::FrameDriver& d,bool down,bool one,bool two=false) {
    FrameInput input{};
    input.pads[0].down=down;input.pads[0].one=one;input.pads[0].two=two;
    for (unsigned i=0;i<6;++i) run(d,input);
    idle(d,40);
}
// An accepted request opens in its own frame, or in the next one when the
// walking pass outlasts the first.
void open(app::FrameDriver& d) {
    d.run({});
    if (d.menu_pending()) d.run({});
    check(!d.menu_pending(),"a request lasted more than two frames");
}
unsigned mode(app::FrameDriver& d) { return d.machine().peek(0xc202); }
void close(app::FrameDriver& d) {
    d.close_menu();
    for (unsigned i=0;i<100 && d.menu_active();++i) d.run({});
    check(!d.menu_active(),"Options did not close");
}
// Title, Continue, first saved game, then the place it was saved in.
void load(app::FrameDriver& d) {
    idle(d,240);tap(d,true,false);tap(d,false,true);idle(d,60);
    for (unsigned i=0;i<20 && mode(d)!=9;++i) { tap(d,false,true);idle(d,60); }
    idle(d,300);
    check(mode(d)==9,"the save did not load on a map");
}
void standing(app::FrameDriver& d,const char* where) {
    constexpr unsigned presses=300;
    unsigned ignored=0;
    for (unsigned n=0;n<presses;++n) {
        idle(d,1+(n*7)%41);
        if (d.request_menu()) open(d);
        if (d.menu_active()) close(d); else ++ignored;
    }
    std::cout<<"standing still "<<where<<": "<<ignored<<" of "<<presses<<" presses ignored\n";
    check(!ignored,"a press while standing still did nothing");
}
void walking(app::FrameDriver& d) {
    std::uint32_t random=1;
    unsigned opened=0,expired=0,scenes=0;
    bool elsewhere=false;
    for (unsigned n=0;n<350;++n) {
        random=random*1664525u+1013904223u;
        if (mode(d)!=9) {
            if (!elsewhere) ++scenes;
            elsewhere=true;
            check(!d.request_menu(),"a press was accepted outside the walk");
            tap(d,false,(random>>24)&1,!((random>>24)&1));
            continue;
        }
        elsewhere=false;
        FrameInput step{};
        auto& pad=step.pads[0];
        (((random>>20)&3)==0 ? pad.up : ((random>>20)&3)==1 ? pad.down : ((random>>20)&3)==2 ? pad.left : pad.right)=true;
        for (unsigned i=0;i<1+((random>>24)&31);++i) run(d,step);
        // The press lands on the first frame that admits it after the step.
        for (unsigned i=0;i<24;++i) {
            if (!d.request_menu()) { run(d,{});continue; }
            open(d);
            if (d.menu_active()) {
                check(mode(d)==9 && !d.machine().peek(0xc265),"Options opened outside the walk");
                ++opened;close(d);
            } else {
                ++expired;idle(d,30);
            }
            break;
        }
    }
    std::cout<<"walking: "<<opened<<" opened, "<<expired<<" expired, "<<scenes<<" other scenes\n";
    check(opened>100 && scenes>2,"the walk did not cover enough");
}
}
int main(int argc,char** argv) {
    try {
        // The cartridge, a save in a town and a save on the world map.
        if (argc!=4) return 1;
        for (int i=1;i<4;++i) if (!*argv[i] || !std::filesystem::is_regular_file(argv[i])) return 77;
        const auto rom=app::load_rom(argv[1]);
        const auto root=std::filesystem::temp_directory_path()/("psmodern-options-press-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        for (const bool world:{false,true}) {
            const auto folder=root/(world ? "world" : "town");
            std::filesystem::create_directories(folder);
            std::filesystem::copy_file(argv[world ? 3 : 2],folder/(rom.version==RomVersion::us_rev_a ? "phantasy-star-us-rev-a.sav" : "phantasy-star-brazil.sav"));
            app::FrameDriver d(rom.rom,app::SaveStore(folder,rom.version));
            load(d);
            // Areas 0 to 3 are the world maps.
            check((d.machine().peek(0xc308)<4)==world,"the save is in the wrong kind of place");
            standing(d,world ? "on the world map" : "in a town");
            if (!world) walking(d);
        }
        test::remove_temporary_folder(root);
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
