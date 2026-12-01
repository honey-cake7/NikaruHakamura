#pragma once

#include "bitboard.h"
#include <array>
#include <cassert>


/*
for KNiGHT
North-North-East (2 up, 1 East): +16 + 1 = +17 (bb << 17)
North-North-West (2 up, 1 West): +16 - 1 = +15 (bb << 15)
North-East-East (1 up, 2 East): +8 + 2 = +10 (bb << 10)
North-West-West (1 up, 2 West): +8 - 2 = +6 (bb << 6)
South-East-East (1 down, 2 East): -8 + 2 = -6 (bb >> 6)
South-West-West (1 down, 2 West): -8 - 2 = -10 (bb >> 10)
South-South-East (2 down, 1 East): -16 + 1 = -15 (bb >> 15)
South-South-West (2 down, 1 West): -16 - 1 = -17 (bb >> 17)
*/
// File masks used to prevent bits from wrapping across the A/H board edges.
inline constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
inline constexpr Bitboard FILE_B_BB = FILE_A_BB << 1;
inline constexpr Bitboard FILE_G_BB = FILE_A_BB << 6;
inline constexpr Bitboard FILE_H_BB = FILE_A_BB << 7;

inline constexpr Bitboard NOT_A_FILE  = ~FILE_A_BB;
inline constexpr Bitboard NOT_H_FILE  = ~FILE_H_BB;
inline constexpr Bitboard NOT_AB_FILE = ~(FILE_A_BB | FILE_B_BB);
inline constexpr Bitboard NOT_GH_FILE = ~(FILE_G_BB | FILE_H_BB);

namespace detail {

// Compute the Knight attack bitboard for a single square at compile time.
consteval Bitboard compute_knight_attacks(Square sq) {
    Bitboard bb = 1ULL << sq;
    Bitboard attacks = 0ULL;
    //& not a file is used so that we can avoid wrap around of bits
    
    // 1 file East (+17, -15) cannot land on File A
    attacks |= (bb << 17) & NOT_A_FILE;   
    attacks |= (bb >> 15) & NOT_A_FILE;

    // 1 file West (+15, -17) cannot land on File H
    attacks |= (bb << 15) & NOT_H_FILE;
    attacks |= (bb >> 17) & NOT_H_FILE;

    // 2 files East (+10, -6) cannot land on File A or File B
    attacks |= (bb << 10) & NOT_AB_FILE;
    attacks |= (bb >> 6)  & NOT_AB_FILE;

    // 2 files West (+6, -10) cannot land on File G or File H
    attacks |= (bb << 6)  & NOT_GH_FILE;
    attacks |= (bb >> 10) & NOT_GH_FILE;

    return attacks;
}

consteval std::array<Bitboard, SQUARE_NB> init_knight_attacks() {
    std::array<Bitboard, SQUARE_NB> table{};
    for (int sq = 0; sq < SQUARE_NB; ++sq) {
        table[sq] = compute_knight_attacks(static_cast<Square>(sq));
    }
    return table;
}


/*
How King attacks work (example: King 'K' on D4):
Goal: Light up all 8 neighboring squares around K, without lighting up K itself.

  Rank 5:  [C5] [D5] [E5]   <-- Step 2: Shift the 3-wide row UP (+8)
  Rank 4:  [C4]  K   [E4]   <-- Step 1: Find Left (-1) and Right (+1) neighbors
  Rank 3:  [C3] [D3] [E3]   <-- Step 2: Shift the 3-wide row DOWN (-8)

Why K's own square is NOT included in the result:
- `attacks` starts with ONLY the left & right squares (not K).
- When we include K in `bb` to form a 3-wide row and shift UP/DOWN,
  K moves to D5 and D3—leaving D4 itself empty in `attacks`.
*/
consteval Bitboard compute_king_attacks(Square sq) {
    Bitboard bb = 1ULL << sq;

    // Step 1: Grab East (+1) and West (-1) squares, blocking wrap across A/H edges.
    Bitboard attacks = ((bb << 1) & NOT_A_FILE) | ((bb >> 1) & NOT_H_FILE);

    // Step 2: Add the King to form a 3-square horizontal row, then copy it 1 rank up and 1 rank down.
    bb |= attacks;
    attacks |= (bb << 8) | (bb >> 8);

    return attacks;
}

consteval std::array<Bitboard, SQUARE_NB> init_king_attacks() {
    std::array<Bitboard, SQUARE_NB> table{};
    for (int sq = 0; sq < SQUARE_NB; ++sq) {
        table[sq] = compute_king_attacks(static_cast<Square>(sq));
    }
    return table;
}

/*
How Pawn attacks work (captures only; forward pushes are handled in move generation):
- Pawns are directional: White attacks UP (+8), Black attacks DOWN (-8).
- White Pawn on D4: attacks North-West (+7 -> C5) and North-East (+9 -> E5).
- Black Pawn on D4: attacks South-West (-9 -> C3) and South-East (-7 -> E3).
- Edge guard: moving East cannot land on File A; moving West cannot land on File H.
*/
consteval Bitboard compute_pawn_attacks(Color c, Square sq) {
    Bitboard bb = 1ULL << sq;
    if (c == WHITE) {
        return ((bb << 9) & NOT_A_FILE) | ((bb << 7) & NOT_H_FILE);
    } else {
        return ((bb >> 7) & NOT_A_FILE) | ((bb >> 9) & NOT_H_FILE);
    }
}

consteval std::array<std::array<Bitboard, SQUARE_NB>, COLOR_NB> init_pawn_attacks() {
    std::array<std::array<Bitboard, SQUARE_NB>, COLOR_NB> table{};
    for (int c = WHITE; c < COLOR_NB; ++c) {
        for (int sq = 0; sq < SQUARE_NB; ++sq) {
            table[c][sq] = compute_pawn_attacks(static_cast<Color>(c), static_cast<Square>(sq));
        }
    }
    return table;
}

} // namespace detail

// Precomputed compile-time lookup tables for Leaper attacks (all 64 squares).
inline constexpr std::array<Bitboard, SQUARE_NB> KNIGHT_ATTACKS = detail::init_knight_attacks();
inline constexpr std::array<Bitboard, SQUARE_NB> KING_ATTACKS   = detail::init_king_attacks();
inline constexpr std::array<std::array<Bitboard, SQUARE_NB>, COLOR_NB> PAWN_ATTACKS = detail::init_pawn_attacks();

// O(1) lookup of Knight attack bitboard from square `sq`.
inline constexpr Bitboard knight_attacks(Square sq) {
    assert(sq < SQUARE_NB);
    return KNIGHT_ATTACKS[sq];
}

// O(1) lookup of King attack bitboard from square `sq`.
inline constexpr Bitboard king_attacks(Square sq) {
    assert(sq < SQUARE_NB);
    return KING_ATTACKS[sq];
}

// O(1) lookup of Pawn diagonal attack bitboard for color `c` from square `sq`.
inline constexpr Bitboard pawn_attacks(Color c, Square sq) {
    assert(c < COLOR_NB);
    assert(sq < SQUARE_NB);
    return PAWN_ATTACKS[c][sq];
}
