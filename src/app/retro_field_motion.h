// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace psmodern::app::retro {
class Cartridge;
struct WindowState;

// The pictured name table is also the record of what each native window has
// drawn. A restored row no longer matches its cartridge layout. Enhanced
// draws the lists elsewhere, so a cell that a list or message holds on the
// cartridge says nothing about an open window beneath it. The row's other
// cells decide, and covered HP and MP come from the RAM of the same picture.
struct FieldMotion {
    bool active=false;
    std::array<unsigned,4> cards{};
    std::array<unsigned,4> party_hp{}, party_mp{};
    unsigned actor_rows=0, command_rows=0, enemy_rows=0, enemy_stat_rows=0;
    std::optional<unsigned> actor_member, command_arrow;
    std::array<unsigned,8> enemy_hp{};
    FieldMotion()=default;
    FieldMotion(const Cartridge& data,std::span<const std::uint8_t,64*24> name_table,bool in_battle=false,
                const WindowState* windows=nullptr);
    bool cards_visible() const;
    bool visible() const;
};
}
