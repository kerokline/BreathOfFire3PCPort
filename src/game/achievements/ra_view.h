// The PlayStation-shaped view of the game's memory, for RetroAchievements
// (IDEAS I76; docs/achievements-round.md stage C; the pairs' evidence is
// docs/retroachievements-feasibility.md sections 8 and 9).
//
// RetroAchievements' set for the PlayStation game (RA game 11269) reads the
// US disc's work memory by address. The port keeps the same variables at
// other places, some in records of another stride. This view answers a read
// at a PlayStation address with the PC's bytes for the same variable.
//
// An address with no PC answer reads as absent (0 bytes). rcheevos then turns
// off every achievement that reads it and marks it unsupported
// (rc_client_validate_addresses), so a rule never runs on a made-up value.
#pragma once

#include <cstdint>

namespace bof3 {

// The library's reader (rl_ach_read_fn): `address` is RetroAchievements'
// PlayStation address, the physical one (KSEG0 0x80143F00 is 0x143F00).
// Copies up to `num_bytes` into `buffer` and returns how many it copied: it
// stops at the first byte with no PC answer.
std::uint32_t RaView_Read(std::uint32_t address, std::uint8_t* buffer, std::uint32_t num_bytes, void* ud);

// Checks the view's tables against each other, once, before the first read:
// two ranges that claim the same PlayStation address are a Fatal.
void RaView_Check();

}  // namespace bof3
