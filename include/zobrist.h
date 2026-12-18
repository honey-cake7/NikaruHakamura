#pragma once

#include "attacks.h"
#include "types.h"
#include <array>
#include <cstdint>

/*
Zobrist Hashing Keys (Phase 5, Step 5.1):
- Every independent "fact" about a position owns one fixed random 64-bit key:
    piece P stands on square S  -> 12 x 64 = 768 keys
    castling rights combination ->           16 entries (CASTLE_NONE is 0)
    en passant file             ->            8 keys
    Black to move               ->            1 key
- A position's hash is the XOR of the keys of all facts that are currently true.
- XOR is its own inverse (h ^ k ^ k == h), so adding a fact and removing it are
  the same single instruction, and a move only touches the few facts it changes.
*/
struct ZobristKeys {
    std::array<std::array<uint64_t, SQUARE_NB>, PIECE_NB> piece_square{};
    std::array<uint64_t, 16> castling{};
    std::array<uint64_t, FILE_NB> en_passant_file{};
    uint64_t black_to_move = 0;
};

namespace detail {

// Fixed seed: the same position always gets the same hash, in every run and build.
consteval ZobristKeys init_zobrist_keys() {
    XorShift64 rng(0x9E3779B97F4A7C15ULL);
    ZobristKeys keys{};

    for (auto& squares : keys.piece_square) {
        for (uint64_t& key : squares) key = rng.next();
    }
    // Index 0 (CASTLE_NONE) stays 0: "no rights" contributes nothing to the hash.
    for (std::size_t rights = 1; rights < keys.castling.size(); ++rights) {
        keys.castling[rights] = rng.next();
    }
    for (uint64_t& key : keys.en_passant_file) key = rng.next();
    keys.black_to_move = rng.next();

    return keys;
}

} // namespace detail

// Compile-time key tables (~6.3 KB, fits inside L1 data cache).
inline constexpr ZobristKeys ZOBRIST = detail::init_zobrist_keys();
