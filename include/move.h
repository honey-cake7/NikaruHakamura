#pragma once

#include "types.h"
#include <array>
#include <cassert>
#include <cstdint>
#include <string>
#include <type_traits>

/*
4-bit Move Flag encoding (bits 12..15 of a 16-bit Move):
  Bit 3 (8): Promotion bit (1 = promotion)
  Bit 2 (4): Capture bit   (1 = capture)
  Bits 1..0: Special subtype / Promotion piece offset (0=N, 1=B, 2=R, 3=Q)
*/
enum MoveFlag : uint8_t {
    QUIET                = 0,  // 0000
    DOUBLE_PAWN_PUSH     = 1,  // 0001
    KING_CASTLE          = 2,  // 0010
    QUEEN_CASTLE         = 3,  // 0011
    CAPTURE              = 4,  // 0100
    EN_PASSANT           = 5,  // 0101 (capture bit set)
    PROMO_KNIGHT         = 8,  // 1000 (promo bit set)
    PROMO_BISHOP         = 9,  // 1001
    PROMO_ROOK           = 10, // 1010
    PROMO_QUEEN          = 11, // 1011
    PROMO_KNIGHT_CAPTURE = 12, // 1100 (promo + capture bits set)
    PROMO_BISHOP_CAPTURE = 13, // 1101
    PROMO_ROOK_CAPTURE   = 14, // 1110
    PROMO_QUEEN_CAPTURE  = 15  // 1111
};

/*
16-bit Packed Move Layout:
  Bits  0..5  (6 bits): source square (0..63)
  Bits  6..11 (6 bits): target square (0..63)
  Bits 12..15 (4 bits): MoveFlag (0..15)
*/
class Move {
public:
    constexpr Move() = default;
    explicit constexpr Move(uint16_t raw) : data_(raw) {}

    constexpr Move(Square from, Square to, MoveFlag flags = QUIET)
        : data_(static_cast<uint16_t>(from | (to << 6) | (static_cast<uint16_t>(flags) << 12))) {
        assert(from < SQUARE_NB);
        assert(to < SQUARE_NB);
    }

    constexpr Square from() const { return static_cast<Square>(data_ & 0x3F); }
    constexpr Square to() const { return static_cast<Square>((data_ >> 6) & 0x3F); }
    constexpr MoveFlag flags() const { return static_cast<MoveFlag>(data_ >> 12); }

    constexpr bool is_capture() const { return (flags() & 0x4) != 0; }
    constexpr bool is_promotion() const { return (flags() & 0x8) != 0; }
    constexpr bool is_en_passant() const { return flags() == EN_PASSANT; }
    constexpr bool is_castle() const { return flags() == KING_CASTLE || flags() == QUEEN_CASTLE; }
    constexpr bool is_double_push() const { return flags() == DOUBLE_PAWN_PUSH; }

    // Extract promoted piece type (KNIGHT=1, BISHOP=2, ROOK=3, QUEEN=4) in 1 addition.
    constexpr PieceType promotion_type() const {
        assert(is_promotion());
        return static_cast<PieceType>((flags() & 0x3) + KNIGHT);
    }

    constexpr bool is_ok() const { return data_ != 0; }
    constexpr uint16_t raw() const { return data_; }

    constexpr bool operator==(const Move&) const = default;

    // Format move in standard UCI notation (e.g. "e2e4", "e7e8q", "0000" for null move).
    std::string to_uci() const {
        if (!is_ok()) return "0000";
        std::string uci = square_to_str(from()) + square_to_str(to());
        if (is_promotion()) {
            constexpr char promo_chars[] = {'?', 'n', 'b', 'r', 'q'};
            uci += promo_chars[promotion_type()];
        }
        return uci;
    }

private:
    uint16_t data_ = 0;
};

inline constexpr Move MOVE_NONE{};

static_assert(sizeof(Move) == 2, "Move must stay packed in exactly 2 bytes");
static_assert(std::is_trivially_copyable_v<Move>, "Move must be trivially copyable");

/*
Zero-allocation, stack-allocated move container (Phase 4, Step 4.2):
- Holds up to 256 moves directly on the CPU stack (no std::vector heap allocations).
- Max legal moves in any reachable chess position is 218, so 256 is safely above the ceiling.
- Total size: ~516 bytes (fits cleanly inside L1 data cache).
*/
class MoveList {
public:
    static constexpr int MAX_MOVES = 256;

    constexpr void push(Move m) {
        assert(count_ < MAX_MOVES);
        moves_[count_++] = m;
    }

    constexpr void push(Square from, Square to, MoveFlag flags = QUIET) {
        push(Move(from, to, flags));
    }

    constexpr void clear() { count_ = 0; }
    constexpr int size() const { return count_; }
    constexpr bool empty() const { return count_ == 0; }

    constexpr Move operator[](int idx) const {
        assert(idx >= 0 && idx < count_);
        return moves_[idx];
    }

    constexpr Move& operator[](int idx) {
        assert(idx >= 0 && idx < count_);
        return moves_[idx];
    }

    // Standard iterators for range-based `for (Move m : list)` and std::swap/sort
    constexpr Move* begin() { return moves_.data(); }
    constexpr Move* end() { return moves_.data() + count_; }
    constexpr const Move* begin() const { return moves_.data(); }
    constexpr const Move* end() const { return moves_.data() + count_; }

private:
    std::array<Move, MAX_MOVES> moves_{};
    int count_ = 0;
};

static_assert(sizeof(MoveList) <= 520, "MoveList should fit compactly in ~516 bytes");
