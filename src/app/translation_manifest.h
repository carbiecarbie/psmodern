// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <string_view>

namespace psmodern::app::manifest {
struct Entry { std::string_view name; std::size_t size; std::string_view digest; };
inline constexpr Entry scripts[]={
#include "translation_manifest.inc"
#include "translation_manifest_added.inc"
};
// The shared index and menus plus only the Brazilian files from tag v2.7.
inline constexpr Entry brazil[]={
    {"script.yaml", 223396, "0ea02e0db83a292b640dbaffd1aa4127673de74baca93736625dd26322ed8382"},
    {"menus.yaml", 15288, "58152552d482e59e1db194f16d5004a84cf123a2febd904b1171b42b589cb57d"},
    {"pt-br/script.yaml", 78520, "7ffc7e6bd8ca545248413ef8518439c91456e9b1d7e48edd3e7c096e971c1ece"},
    {"pt-br/menus.yaml", 5811, "2d78b2dec05c9c8c87fa30dd13eddf68b2d16bfcf23ebd3ea777fc3c724138a8"},
    {"pt-br/lists.asm", 4486, "726b7258a177bc52f6317143501d216fa92125887d34dd89e2654a038e373c88"},
    {"pt-br/articles.asm", 1056, "bb156d5e91375ff3bdfada4eb87e890dcb7a8fa38ea1e80be63e020817ddefe1"},
    {"pt-br/pronouns.asm", 186, "5592c421f8c811602bc09bb4513169b30040e1d859a88d08b6777d2bb09400bb"},
    {"pt-br/plurals.asm", 219, "4d7a8b7cd7be50dc2edee28e3fdf80d656e5d0396c7751da84b45e2859e3ff80"},
};
}
