#pragma once

#include "bitboard.h"
#include <array>
#include <cassert>
#include <cstddef>
#include <utility>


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

inline constexpr std::array<std::pair<int, int>, 4> ROOK_DIRS   = {{{0, 1}, {0, -1}, {1, 0}, {-1, 0}}};
inline constexpr std::array<std::pair<int, int>, 4> BISHOP_DIRS = {{{1, 1}, {-1, 1}, {1, -1}, {-1, -1}}};

/*
How Slider Blocker Masks work (Phase 3, Step 3.1):
- Sliding pieces (Rook, Bishop) stop when they hit another piece.
- However, squares on the outer edge of a ray do NOT affect the ray's length:
  whether an edge square is occupied or empty, the slider stops there either way.
- Therefore, we exclude the outer endpoint of each ray, shrinking the number of
  relevant blocker bits from 14 down to at most 12 (Rooks) or 9 (Bishops).
*/
consteval Bitboard compute_slider_mask(Square sq, const std::array<std::pair<int, int>, 4>& dirs) {
    int f0 = square_file(sq);
    int r0 = square_rank(sq);
    Bitboard mask = 0ULL;

    for (auto [df, dr] : dirs) {
        int f = f0 + df;
        int r = r0 + dr;
        while (f >= FILE_A && f <= FILE_H && r >= RANK_1 && r <= RANK_8 &&
               f + df >= FILE_A && f + df <= FILE_H &&
               r + dr >= RANK_1 && r + dr <= RANK_8) {
            mask |= 1ULL << make_square(static_cast<File>(f), static_cast<Rank>(r));
            f += df;
            r += dr;
        }
    }
    return mask;
}

consteval std::array<Bitboard, SQUARE_NB> init_slider_masks(const std::array<std::pair<int, int>, 4>& dirs) {
    std::array<Bitboard, SQUARE_NB> table{};
    for (int sq = 0; sq < SQUARE_NB; ++sq) {
        table[sq] = compute_slider_mask(static_cast<Square>(sq), dirs);
    }
    return table;
}

/*
How Reference Ray-Casters work (Phase 3, Step 3.2):
- Walk outward along each ray direction (df, dr) starting 1 square away from `sq`.
- Unlike blocker masks, we DO walk all the way to the board edge (0..7).
- Every visited square is added to `attacks`, INCLUDING the first blocker we hit
  (because a slider can capture an enemy blocker or defend a friendly blocker).
- Once a blocker is hit (`(occupancy & sq_bit) != 0`), the ray stops (`break`).
*/
inline constexpr Bitboard compute_slider_attacks_on_the_fly(
    Square sq, Bitboard occupancy, const std::array<std::pair<int, int>, 4>& dirs) {
    int f0 = square_file(sq);
    int r0 = square_rank(sq);
    Bitboard attacks = 0ULL;

    for (auto [df, dr] : dirs) {
        int f = f0 + df;
        int r = r0 + dr;
        while (f >= FILE_A && f <= FILE_H && r >= RANK_1 && r <= RANK_8) {
            Bitboard sq_bit = 1ULL << make_square(static_cast<File>(f), static_cast<Rank>(r));
            attacks |= sq_bit;
            if (occupancy & sq_bit) {
                break;
            }
            f += df;
            r += dr;
        }
    }
    return attacks;
}

} // namespace detail

// Precomputed compile-time lookup tables for Leaper attacks (all 64 squares).
inline constexpr std::array<Bitboard, SQUARE_NB> KNIGHT_ATTACKS = detail::init_knight_attacks();
inline constexpr std::array<Bitboard, SQUARE_NB> KING_ATTACKS   = detail::init_king_attacks();
inline constexpr std::array<std::array<Bitboard, SQUARE_NB>, COLOR_NB> PAWN_ATTACKS = detail::init_pawn_attacks();

// Precomputed compile-time blocker masks for Magic Bitboards (all 64 squares).
inline constexpr std::array<Bitboard, SQUARE_NB> ROOK_MASKS   = detail::init_slider_masks(detail::ROOK_DIRS);
inline constexpr std::array<Bitboard, SQUARE_NB> BISHOP_MASKS = detail::init_slider_masks(detail::BISHOP_DIRS);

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

// O(1) lookup of relevant blocker mask for a Rook on square `sq`.
inline constexpr Bitboard rook_mask(Square sq) {
    assert(sq < SQUARE_NB);
    return ROOK_MASKS[sq];
}

// O(1) lookup of relevant blocker mask for a Bishop on square `sq`.
inline constexpr Bitboard bishop_mask(Square sq) {
    assert(sq < SQUARE_NB);
    return BISHOP_MASKS[sq];
}

// Reference ray-caster for Rook attacks (used to populate & verify Magic tables).
inline constexpr Bitboard rook_attacks_on_the_fly(Square sq, Bitboard occupancy) {
    assert(sq < SQUARE_NB);
    return detail::compute_slider_attacks_on_the_fly(sq, occupancy, detail::ROOK_DIRS);
}

// Reference ray-caster for Bishop attacks (used to populate & verify Magic tables).
inline constexpr Bitboard bishop_attacks_on_the_fly(Square sq, Bitboard occupancy) {
    assert(sq < SQUARE_NB);
    return detail::compute_slider_attacks_on_the_fly(sq, occupancy, detail::BISHOP_DIRS);
}

// Map subset integer `index` (0 .. 2^bits - 1) onto the set bits of `mask`.
inline constexpr Bitboard set_occupancy(int index, int bits_in_mask, Bitboard mask) {
    Bitboard occupancy = 0ULL;
    for (int i = 0; i < bits_in_mask; ++i) {
        Square sq = pop_lsb(mask);
        if (index & (1 << i)) {
            set_bit(occupancy, sq);
        }
    }
    return occupancy;
}

// Fast 64-bit XorShift PRNG for discovering sparse magic numbers.
struct XorShift64 {
    uint64_t state;

    explicit constexpr XorShift64(uint64_t seed = 1804289383ULL) : state(seed) {}

    constexpr uint64_t next() {
        uint64_t x = state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return state = x;
    }

    // ANDing three random values yields a sparse ~8-bit number (ideal for magic hashing).
    constexpr uint64_t next_sparse() {
        return next() & next() & next();
    }
};

/*
How Magic Number Search works (Phase 3, Step 3.3):
- For square `sq`, enumerate all 2^k blocker subsets and their exact ray-cast attacks.
- Test sparse 64-bit candidates `magic` via `(blockers * magic) >> (64 - k)`.
- Two different blocker subsets are allowed to collide at the same index ONLY IF
  they produce the exact same attack bitboard (constructive collision).
- Any destructive collision (same index, different attack) rejects the candidate.
*/
inline uint64_t find_magic_number(Square sq, bool is_rook, XorShift64& rng) {
    assert(sq < SQUARE_NB);
    Bitboard mask = is_rook ? rook_mask(sq) : bishop_mask(sq);
    int relevant_bits = count_bits(mask);
    int occupancy_count = 1 << relevant_bits;

    std::array<Bitboard, 4096> occupancies{};
    std::array<Bitboard, 4096> attacks{};
    for (int i = 0; i < occupancy_count; ++i) {
        occupancies[i] = set_occupancy(i, relevant_bits, mask);
        attacks[i] = is_rook ? rook_attacks_on_the_fly(sq, occupancies[i])
                             : bishop_attacks_on_the_fly(sq, occupancies[i]);
    }

    std::array<Bitboard, 4096> used_attacks{};
    std::array<uint32_t, 4096> seen_epoch{};
    uint32_t epoch = 0;

    while (true) {
        uint64_t magic = rng.next_sparse();

        // Quick rejection: good magics pack enough set bits into the top byte
        if (count_bits((mask * magic) & 0xFF00000000000000ULL) < 6) {
            continue;
        }

        ++epoch;
        bool collision = false;
        for (int i = 0; i < occupancy_count; ++i) {
            uint64_t idx = (occupancies[i] * magic) >> (64 - relevant_bits);
            if (seen_epoch[idx] != epoch) {
                seen_epoch[idx] = epoch;
                used_attacks[idx] = attacks[i];
            } else if (used_attacks[idx] != attacks[i]) {
                collision = true;
                break;
            }
        }

        if (!collision) {
            return magic;
        }
    }
}

inline uint64_t find_magic_number(Square sq, bool is_rook) {
    XorShift64 rng;
    return find_magic_number(sq, is_rook, rng);
}

// Per-square metadata required for O(1) Magic Bitboard hashing.
struct MagicEntry {
    Bitboard mask;
    uint64_t magic;
    int shift;
};

namespace detail {

/*
Magic Bitboard Lookup Tables (Phase 3, Step 3.4):
- ROOK_ATTACKS:   64 squares x 4096 entries = 2 MB
- BISHOP_ATTACKS: 64 squares x 512 entries  = 256 KB
Populated once at program startup in static storage (zero heap allocations).
*/
struct SliderTables {
    std::array<MagicEntry, SQUARE_NB> rook_magics{};
    std::array<MagicEntry, SQUARE_NB> bishop_magics{};
    std::array<std::array<Bitboard, 4096>, SQUARE_NB> rook_attacks{};
    std::array<std::array<Bitboard, 512>, SQUARE_NB> bishop_attacks{};

    template <std::size_t TableSize>
    static void init_square_table(Square sq, bool is_rook, XorShift64& rng,
                                  MagicEntry& entry, std::array<Bitboard, TableSize>& table) {
        Bitboard mask = is_rook ? rook_mask(sq) : bishop_mask(sq);
        int bits = count_bits(mask);
        uint64_t magic = find_magic_number(sq, is_rook, rng);
        entry = {mask, magic, 64 - bits};

        int count = 1 << bits;
        for (int i = 0; i < count; ++i) {
            Bitboard occ = set_occupancy(i, bits, mask);
            uint64_t idx = (occ * magic) >> (64 - bits);
            table[idx] = is_rook ? rook_attacks_on_the_fly(sq, occ)
                                 : bishop_attacks_on_the_fly(sq, occ);
        }
    }

    SliderTables() {
        XorShift64 rng;
        for (int sq = 0; sq < SQUARE_NB; ++sq) {
            Square s = static_cast<Square>(sq);
            init_square_table(s, true, rng, rook_magics[sq], rook_attacks[sq]);
            init_square_table(s, false, rng, bishop_magics[sq], bishop_attacks[sq]);
        }
    }
};

inline const SliderTables SLIDER_TABLES{};

} // namespace detail

// O(1) Magic Bitboard lookup for Rook attacks on square `sq` given board `occupancy`.
inline Bitboard rook_attacks(Square sq, Bitboard occupancy) {
    assert(sq < SQUARE_NB);
    const MagicEntry& m = detail::SLIDER_TABLES.rook_magics[sq];
    return detail::SLIDER_TABLES.rook_attacks[sq][((occupancy & m.mask) * m.magic) >> m.shift];
}

// O(1) Magic Bitboard lookup for Bishop attacks on square `sq` given board `occupancy`.
inline Bitboard bishop_attacks(Square sq, Bitboard occupancy) {
    assert(sq < SQUARE_NB);
    const MagicEntry& m = detail::SLIDER_TABLES.bishop_magics[sq];
    return detail::SLIDER_TABLES.bishop_attacks[sq][((occupancy & m.mask) * m.magic) >> m.shift];
}

// O(1) Magic Bitboard lookup for Queen attacks on square `sq` (Rook | Bishop).
inline Bitboard queen_attacks(Square sq, Bitboard occupancy) {
    return rook_attacks(sq, occupancy) | bishop_attacks(sq, occupancy);
}
