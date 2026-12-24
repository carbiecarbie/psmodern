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
void idle(app::FrameDriver& d,unsigned frames) { for (unsigned i=0;i<frames;++i) d.run({}); }
void tap(app::FrameDriver& d,bool down,bool one,bool two=false) {
    FrameInput input{};
    input.pads[0].down=down;input.pads[0].one=one;input.pads[0].two=two;
    for (unsigned i=0;i<6;++i) d.run(input);
    idle(d,40);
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
void standing(app::FrameDriver& d) {
    constexpr unsigned presses=300;
    unsigned ignored=0;
    for (unsigned n=0;n<presses;++n) {
        idle(d,1+(n*7)%41);
        if (d.request_menu()) d.run({});
        if (d.menu_active()) close(d); else ++ignored;
    }
    std::cout<<"standing still: "<<ignored<<" of "<<presses<<" presses ignored\n";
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
        for (unsigned i=0;i<1+((random>>24)&31);++i) d.run(step);
        // The press lands on the first frame that admits it after the step.
        for (unsigned i=0;i<24;++i) {
            if (!d.request_menu()) { d.run({});check(!d.menu_active(),"a refused press opened Options");continue; }
            d.run({});
            if (d.menu_active()) {
                check(mode(d)==9 && !d.machine().peek(0xc265),"Options opened outside the walk");
                ++opened;close(d);
            } else {
                ++expired;
                for (unsigned later=0;later<30;++later) { d.run({});check(!d.menu_active(),"a press opened Options later"); }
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
        if (argc!=3) return 1;
        if (!*argv[1] || !std::filesystem::is_regular_file(argv[1]) || !std::filesystem::is_regular_file(argv[2])) return 77;
        const auto rom=app::load_rom(argv[1]);
        const auto root=std::filesystem::temp_directory_path()/("psmodern-options-press-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        std::filesystem::create_directories(root);
        std::filesystem::copy_file(argv[2],root/(rom.version==RomVersion::us_rev_a ? "phantasy-star-us-rev-a.sav" : "phantasy-star-brazil.sav"));
        {
            app::FrameDriver d(rom.rom,app::SaveStore(root,rom.version));
            load(d);
            standing(d);
            walking(d);
        }
        test::remove_temporary_folder(root);
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
