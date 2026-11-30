#pragma once

#include "types.h"
#include <bit>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

// Return a bitboard with a single bit set at square `sq`.
// Uses 1ULL (64-bit unsigned) to prevent 32-bit shift undefined behavior.
inline constexpr Bitboard square_bb(Square sq) {
    assert(sq < SQUARE_NB);
    return 1ULL << sq;
}

// Return true if the bit at square `sq` is set in `bb`.
inline constexpr bool get_bit(Bitboard bb, Square sq) {
    return (bb & square_bb(sq)) != 0;
}

// Set the bit at square `sq` to 1.
inline constexpr void set_bit(Bitboard& bb, Square sq) {
    bb |= square_bb(sq);
}

// Clear the bit at square `sq` to 0.
inline constexpr void clear_bit(Bitboard& bb, Square sq) {
    bb &= ~square_bb(sq);
}

// Toggle the bit at square `sq` (0 -> 1 or 1 -> 0).
inline constexpr void toggle_bit(Bitboard& bb, Square sq) {
    bb ^= square_bb(sq);
}

// Count total number of set bits (population count).
// Compiles to a single hardware `popcnt` instruction with -march=native.
inline constexpr int count_bits(Bitboard bb) {
    return std::popcount(bb);
}

// Return the square index of the least significant set bit (bitscan forward).
// Requires `bb != 0` because an empty bitboard has no set bit.
// Compiles to hardware `tzcnt` / `bsf`.
inline constexpr Square get_lsb(Bitboard bb) {
    assert(bb != 0);
    return static_cast<Square>(std::countr_zero(bb));
}

// Extract and clear the least significant set bit in O(1) using Kernighan's trick.
inline constexpr Square pop_lsb(Bitboard& bb) {
    Square sq = get_lsb(bb);
    bb &= bb - 1;
    return sq;
}

// Format a bitboard as an 8x8 ASCII grid (Rank 8 at top down to Rank 1 at bottom).
inline std::string bitboard_to_str(Bitboard bb) {
    std::ostringstream out;
    out << "  +---+---+---+---+---+---+---+---+\n";
    for (int r = RANK_8; r >= RANK_1; --r) {
        out << (r + 1) << " |";
        for (int f = FILE_A; f <= FILE_H; ++f) {
            Square sq = make_square(static_cast<File>(f), static_cast<Rank>(r));
            out << (get_bit(bb, sq) ? " X |" : " . |");
        }
        out << "\n  +---+---+---+---+---+---+---+---+\n";
    }
    out << "    a   b   c   d   e   f   g   h\n";
    out << "Bitboard: 0x" << std::hex << std::uppercase << std::setw(16)
        << std::setfill('0') << bb << std::dec << " (bits: " << count_bits(bb) << ")\n";
    return out.str();
}

// Print the visual bitboard representation to stdout.
inline void print_bitboard(Bitboard bb) {
    std::cout << bitboard_to_str(bb);
}
