#pragma once

#include "attacks.h"
#include "bitboard.h"
#include "move.h"
#include "types.h"
#include "zobrist.h"
#include <array>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

inline constexpr std::string_view STARTPOS_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// 4-bit Castling Rights flags (KQkq)
enum CastlingRight : uint8_t {
    CASTLE_NONE = 0,
    WK          = 1 << 0, // White King-side  (K)
    WQ          = 1 << 1, // White Queen-side (Q)
    BK          = 1 << 2, // Black King-side  (k)
    BQ          = 1 << 3, // Black Queen-side (q)
    CASTLE_ALL  = WK | WQ | BK | BQ
};

namespace detail {

/*
Castling rights that SURVIVE a move touching each square (Phase 5, Step 5.2):
- A right is lost forever once its King or Rook leaves home, or its Rook is captured at home.
- All of these are moves that touch (from or to) one of six squares: A1, E1, H1, A8, E8, H8.
- So `rights &= MASK[from] & MASK[to]` covers every case without any branches.
*/
consteval std::array<uint8_t, SQUARE_NB> init_castling_masks() {
    std::array<uint8_t, SQUARE_NB> table{};
    table.fill(CASTLE_ALL);
    table[A1] = CASTLE_ALL & ~WQ;
    table[E1] = CASTLE_ALL & ~(WK | WQ);
    table[H1] = CASTLE_ALL & ~WK;
    table[A8] = CASTLE_ALL & ~BQ;
    table[E8] = CASTLE_ALL & ~(BK | BQ);
    table[H8] = CASTLE_ALL & ~BK;
    return table;
}

} // namespace detail

inline constexpr std::array<uint8_t, SQUARE_NB> CASTLING_MASKS = detail::init_castling_masks();

/*
Undo record filled by make_move() and consumed by unmake_move() (Phase 5, Step 5.3):
- Holds only what cannot be worked out backwards from the Move and the resulting board.
- The caller keeps it in a local variable, so the recursion stack IS the undo stack (no heap).
*/
struct UndoInfo {
    uint64_t hash = 0ULL;
    int halfmove_clock = 0;
    uint8_t castling_rights = CASTLE_NONE;
    Square en_passant_sq = SQUARE_NONE;
    Piece captured = PIECE_NONE;
};

static_assert(sizeof(UndoInfo) == 16, "UndoInfo should stay packed in 16 bytes");

/*
Hybrid Bitboard + Mailbox Board Representation (Phase 4, Step 4.3):
- 12 Piece Bitboards (`pieces_`): fast parallel lookups per piece type & color.
- 3 Occupancy Caches (`color_occ_`, `all_occ_`): instant Magic Bitboard queries.
- 64-Square Mailbox (`mailbox_`): O(1) "what piece is on square sq?" queries.
All three views are kept strictly synchronized by put_piece / remove_piece / move_piece.

Incremental Zobrist Hash (Phase 5, Step 5.1):
- `hash_` is updated by the same mutators (plus the side / castling / en passant setters),
  so it always equals compute_hash() without ever rescanning the board.
*/
class Board {
public:
    Board() { clear(); }

    // Full state comparison (every bitboard, the mailbox, all state fields, and the hash).
    bool operator==(const Board&) const = default;

    void clear() {
        pieces_.fill(0ULL);
        color_occ_.fill(0ULL);
        all_occ_ = 0ULL;
        mailbox_.fill(PIECE_NONE);

        side_to_move_ = WHITE;
        castling_rights_ = CASTLE_NONE;
        en_passant_sq_ = SQUARE_NONE;
        halfmove_clock_ = 0;
        fullmove_number_ = 1;
        hash_ = 0ULL; // Empty board, White to move, no castling, no EP: no facts to XOR in
    }

    // Place a piece onto an empty square, updating bitboards, occupancies, and mailbox.
    void put_piece(Piece p, Square sq) {
        assert(p < PIECE_NB);
        assert(sq < SQUARE_NB);
        assert(mailbox_[sq] == PIECE_NONE);

        Bitboard sq_bb = square_bb(sq);
        pieces_[p] |= sq_bb;
        color_occ_[piece_color(p)] |= sq_bb;
        all_occ_ |= sq_bb;
        mailbox_[sq] = p;
        hash_ ^= ZOBRIST.piece_square[p][sq];
    }

    // Remove the piece currently standing on `sq`.
    void remove_piece(Square sq) {
        assert(sq < SQUARE_NB);
        Piece p = mailbox_[sq];
        assert(p < PIECE_NB);

        Bitboard sq_bb = square_bb(sq);
        pieces_[p] ^= sq_bb;
        color_occ_[piece_color(p)] ^= sq_bb;
        all_occ_ ^= sq_bb;
        mailbox_[sq] = PIECE_NONE;
        hash_ ^= ZOBRIST.piece_square[p][sq];
    }

    // Move a piece from `from` to an empty `to` square.
    void move_piece(Square from, Square to) {
        assert(from < SQUARE_NB && to < SQUARE_NB);
        assert(from != to);
        Piece p = mailbox_[from];
        assert(p < PIECE_NB);
        assert(mailbox_[to] == PIECE_NONE);

        Bitboard move_bb = square_bb(from) | square_bb(to);
        pieces_[p] ^= move_bb;
        color_occ_[piece_color(p)] ^= move_bb;
        all_occ_ ^= move_bb;
        mailbox_[from] = PIECE_NONE;
        mailbox_[to] = p;
        hash_ ^= ZOBRIST.piece_square[p][from] ^ ZOBRIST.piece_square[p][to];
    }

    // --- Accessors ---
    Piece piece_at(Square sq) const {
        assert(sq < SQUARE_NB);
        return mailbox_[sq];
    }

    Bitboard pieces(Piece p) const {
        assert(p < PIECE_NB);
        return pieces_[p];
    }

    Bitboard pieces(Color c, PieceType pt) const {
        assert(c < COLOR_NB && pt < PIECE_TYPE_NB);
        return pieces_[make_piece(c, pt)];
    }

    Bitboard occupancy(Color c) const {
        assert(c < COLOR_NB);
        return color_occ_[c];
    }

    Bitboard all_occ() const { return all_occ_; }

    Color side_to_move() const { return side_to_move_; }
    void set_side_to_move(Color c) {
        assert(c < COLOR_NB);
        if (c != side_to_move_) hash_ ^= ZOBRIST.black_to_move;
        side_to_move_ = c;
    }

    uint8_t castling_rights() const { return castling_rights_; }
    void set_castling_rights(uint8_t rights) {
        assert(rights <= CASTLE_ALL);
        hash_ ^= ZOBRIST.castling[castling_rights_] ^ ZOBRIST.castling[rights];
        castling_rights_ = rights;
    }

    Square en_passant_sq() const { return en_passant_sq_; }
    void set_en_passant_sq(Square sq) {
        assert(sq <= SQUARE_NONE);
        hash_ ^= en_passant_key(en_passant_sq_) ^ en_passant_key(sq);
        en_passant_sq_ = sq;
    }

    int halfmove_clock() const { return halfmove_clock_; }
    void set_halfmove_clock(int clock) { halfmove_clock_ = clock; }

    int fullmove_number() const { return fullmove_number_; }
    void set_fullmove_number(int num) { fullmove_number_ = num; }

    // O(1) read of the incrementally maintained Zobrist hash.
    uint64_t hash() const { return hash_; }

    // Rebuild the Zobrist hash from scratch (reference version, used to verify hash_).
    uint64_t compute_hash() const {
        uint64_t h = 0ULL;
        for (int p = 0; p < PIECE_NB; ++p) {
            Bitboard bb = pieces_[p];
            while (bb) h ^= ZOBRIST.piece_square[p][pop_lsb(bb)];
        }
        h ^= ZOBRIST.castling[castling_rights_];
        h ^= en_passant_key(en_passant_sq_);
        if (side_to_move_ == BLACK) h ^= ZOBRIST.black_to_move;
        return h;
    }

    // Return true if `sq` is attacked by any piece of color `attacker`.
    bool is_square_attacked(Square sq, Color attacker) const {
        assert(sq < SQUARE_NB && attacker < COLOR_NB);

        // Check cheap leaper attacks first using reverse-attack symmetry
        if (pawn_attacks(~attacker, sq) & pieces(attacker, PAWN))   return true;
        if (knight_attacks(sq)          & pieces(attacker, KNIGHT)) return true;
        if (king_attacks(sq)            & pieces(attacker, KING))   return true;

        // Check sliding attacks using Magic Bitboards
        Bitboard diag_sliders = pieces(attacker, BISHOP) | pieces(attacker, QUEEN);
        if (bishop_attacks(sq, all_occ_) & diag_sliders) return true;

        Bitboard ortho_sliders = pieces(attacker, ROOK) | pieces(attacker, QUEEN);
        if (rook_attacks(sq, all_occ_) & ortho_sliders) return true;

        return false;
    }

    // Return true if color `c`'s King is currently in check.
    bool is_in_check(Color c) const {
        Bitboard king_bb = pieces(c, KING);
        if (king_bb == 0ULL) return false;
        return is_square_attacked(get_lsb(king_bb), ~c);
    }

    /*
    Play a pseudo-legal move and report whether it was legal (Phase 5, Step 5.2):
    - Pseudo-legal = the piece really moves that way; it may still leave its own King in check.
    - Returns false if the mover's King ends up attacked, or if castling starts in or passes
      through check. The move HAS been played either way, so after `false` the caller must
      still call unmake_move() with the same `undo` (or discard this board).
    */
    bool make_move(Move m, UndoInfo& undo) {
        const Square from = m.from();
        const Square to = m.to();
        const Color us = side_to_move_;
        const Color them = ~us;
        const PieceType pt = piece_type(mailbox_[from]);

        assert(m.is_ok());
        assert(mailbox_[from] != PIECE_NONE && piece_color(mailbox_[from]) == us);
        assert(!m.is_promotion() || pt == PAWN);

        // 0. Save what the move is about to destroy.
        undo.hash = hash_;
        undo.halfmove_clock = halfmove_clock_;
        undo.castling_rights = castling_rights_;
        undo.en_passant_sq = en_passant_sq_;
        undo.captured = PIECE_NONE;

        bool legal = true;

        // 1. Remove the captured piece. En passant is the only capture where it is not on `to`.
        if (m.is_capture()) {
            const Square captured_sq = captured_square(m);
            undo.captured = mailbox_[captured_sq];
            assert(mailbox_[captured_sq] != PIECE_NONE);
            assert(piece_color(mailbox_[captured_sq]) == them);
            assert(piece_type(mailbox_[captured_sq]) != KING);
            remove_piece(captured_sq);
        }

        // 2. Castling: the King may not start in or cross an attacked square, then the Rook jumps over.
        //    (The King's destination is covered by the common check in step 6.)
        if (m.is_castle()) {
            const Square crossed = castle_rook_to(m); // The Rook lands on the square the King crossed
            const Square rook_from = castle_rook_from(m);
            legal = !is_square_attacked(from, them) && !is_square_attacked(crossed, them);
            assert(mailbox_[rook_from] == make_piece(us, ROOK));
            move_piece(rook_from, crossed);
        }

        // 3. Move the piece itself. A promoting pawn is swapped for the new piece.
        if (m.is_promotion()) {
            remove_piece(from);
            put_piece(make_piece(us, m.promotion_type()), to);
        } else {
            move_piece(from, to);
        }

        // 4. Irreversible state: castling rights, en passant square, 50-move clock.
        set_castling_rights(castling_rights_ & CASTLING_MASKS[from] & CASTLING_MASKS[to]);

        // Record the EP square only if an enemy pawn stands ready to capture there. Otherwise
        // identical positions would hash differently and repetitions would be missed.
        Square ep = SQUARE_NONE;
        if (m.is_double_push()) {
            const Square skipped = pawn_behind(to);
            if (pawn_attacks(us, skipped) & pieces(them, PAWN)) ep = skipped;
        }
        set_en_passant_sq(ep);

        halfmove_clock_ = (pt == PAWN || m.is_capture()) ? 0 : halfmove_clock_ + 1;

        // 5. Pass the turn. The move number goes up after Black moves.
        fullmove_number_ += us;
        set_side_to_move(them);

        // 6. Legality: our own King must not be attacked in the resulting position.
        return legal && !is_in_check(us);
    }

    // Play a move that will never be taken back (e.g. replaying a game's move list).
    bool make_move(Move m) {
        UndoInfo undo;
        return make_move(m, undo);
    }

    /*
    Take back the last move played by make_move() (Phase 5, Step 5.3):
    - `m` and `undo` must be the pair from that call; moves are undone in reverse order.
    - Pieces go back by running make_move()'s piece steps backwards.
    - Irreversible state is copied straight from `undo`.
    */
    void unmake_move(Move m, const UndoInfo& undo) {
        const Square from = m.from();
        const Square to = m.to();
        const Color us = ~side_to_move_; // The side that played the move

        assert(mailbox_[to] != PIECE_NONE && piece_color(mailbox_[to]) == us);
        assert(m.is_capture() == (undo.captured != PIECE_NONE));

        // 1. Move the piece back. A promoted piece turns back into a pawn.
        if (m.is_promotion()) {
            remove_piece(to);
            put_piece(make_piece(us, PAWN), from);
        } else {
            move_piece(to, from);
        }

        // 2. Castling: send the Rook back to its corner.
        if (m.is_castle()) {
            move_piece(castle_rook_to(m), castle_rook_from(m));
        }

        // 3. Put the captured piece back (after step 1, so its square is empty again).
        if (m.is_capture()) {
            put_piece(undo.captured, captured_square(m));
        }

        // 4. Restore the saved state. The hash is overwritten last because steps 1-3 changed it.
        side_to_move_ = us;
        fullmove_number_ -= us;
        castling_rights_ = undo.castling_rights;
        en_passant_sq_ = undo.en_passant_sq;
        halfmove_clock_ = undo.halfmove_clock;
        hash_ = undo.hash;
    }

    // Verify that bitboards, occupancy caches, mailbox, and hash are 100% synchronized.
    bool verify_consistency() const {
        std::array<Bitboard, COLOR_NB> expected_color{};

        for (int p = 0; p < PIECE_NB; ++p) {
            Color c = piece_color(static_cast<Piece>(p));
            expected_color[c] |= pieces_[p];
        }

        if (color_occ_[WHITE] != expected_color[WHITE]) return false;
        if (color_occ_[BLACK] != expected_color[BLACK]) return false;
        if ((color_occ_[WHITE] & color_occ_[BLACK]) != 0ULL) return false;
        if (all_occ_ != (color_occ_[WHITE] | color_occ_[BLACK])) return false;

        for (int sq = 0; sq < SQUARE_NB; ++sq) {
            Square s = static_cast<Square>(sq);
            Piece mb = mailbox_[sq];
            int found_count = 0;
            Piece found_piece = PIECE_NONE;

            for (int p = 0; p < PIECE_NB; ++p) {
                if (get_bit(pieces_[p], s)) {
                    ++found_count;
                    found_piece = static_cast<Piece>(p);
                }
            }
            if (found_count > 1) return false;
            if (found_piece != mb) return false;
        }
        return hash_ == compute_hash();
    }

    // Parse a FEN string (or "startpos") into the board state. Returns false if malformed.
    bool load_fen(std::string_view fen) {
        if (fen == "startpos") {
            fen = STARTPOS_FEN;
        }

        clear();
        std::istringstream ss{std::string(fen)};
        std::string placement, side_str, castle_str, ep_str;

        if (!(ss >> placement >> side_str >> castle_str >> ep_str)) {
            return false;
        }

        // 1. Piece placement (Rank 8 down to Rank 1, File A to File H)
        int rank = RANK_8;
        int file = FILE_A;
        for (char ch : placement) {
            if (ch == '/') {
                if (file != FILE_NB || rank <= RANK_1) return false;
                --rank;
                file = FILE_A;
            } else if (ch >= '1' && ch <= '8') {
                file += (ch - '0');
                if (file > FILE_NB) return false;
            } else {
                Piece p = char_to_piece(ch);
                if (p == PIECE_NONE || file >= FILE_NB) return false;
                put_piece(p, make_square(static_cast<File>(file), static_cast<Rank>(rank)));
                ++file;
            }
        }
        if (rank != RANK_1 || file != FILE_NB) return false;

        // 2. Active side to move
        if (side_str == "w")      set_side_to_move(WHITE);
        else if (side_str == "b") set_side_to_move(BLACK);
        else return false;

        // 3. Castling rights
        uint8_t rights = CASTLE_NONE;
        if (castle_str != "-") {
            for (char ch : castle_str) {
                switch (ch) {
                    case 'K': rights |= WK; break;
                    case 'Q': rights |= WQ; break;
                    case 'k': rights |= BK; break;
                    case 'q': rights |= BQ; break;
                    default:  return false;
                }
            }
        }
        set_castling_rights(rights);

        // 4. En passant target square
        if (ep_str == "-") {
            set_en_passant_sq(SQUARE_NONE);
        } else {
            if (ep_str.size() != 2) return false;
            int ep_file = ep_str[0] - 'a';
            int ep_rank = ep_str[1] - '1';
            if (ep_file < FILE_A || ep_file > FILE_H || ep_rank < RANK_1 || ep_rank > RANK_8) {
                return false;
            }
            set_en_passant_sq(make_square(static_cast<File>(ep_file), static_cast<Rank>(ep_rank)));
        }

        // 5 & 6. Halfmove clock & Fullmove number (optional in shortened EPDs)
        if (ss >> halfmove_clock_) {
            if (halfmove_clock_ < 0) return false;
        } else {
            halfmove_clock_ = 0;
        }
        if (ss >> fullmove_number_) {
            if (fullmove_number_ < 1) return false;
        } else {
            fullmove_number_ = 1;
        }

        return true;
    }

    // Serialize the current board state back into standard FEN notation.
    std::string to_fen() const {
        std::ostringstream out;

        for (int r = RANK_8; r >= RANK_1; --r) {
            int empty_run = 0;
            for (int f = FILE_A; f <= FILE_H; ++f) {
                Piece p = mailbox_[make_square(static_cast<File>(f), static_cast<Rank>(r))];
                if (p == PIECE_NONE) {
                    ++empty_run;
                } else {
                    if (empty_run > 0) {
                        out << empty_run;
                        empty_run = 0;
                    }
                    out << PIECE_CHARS[p];
                }
            }
            if (empty_run > 0) out << empty_run;
            if (r > RANK_1) out << '/';
        }

        out << ' ' << (side_to_move_ == WHITE ? 'w' : 'b') << ' ';
        if (castling_rights_ == CASTLE_NONE) {
            out << '-';
        } else {
            if (castling_rights_ & WK) out << 'K';
            if (castling_rights_ & WQ) out << 'Q';
            if (castling_rights_ & BK) out << 'k';
            if (castling_rights_ & BQ) out << 'q';
        }

        out << ' ' << square_to_str(en_passant_sq_)
            << ' ' << halfmove_clock_
            << ' ' << fullmove_number_;
        return out.str();
    }

    std::string to_str() const {
        std::ostringstream out;
        out << "  +---+---+---+---+---+---+---+---+\n";
        for (int r = RANK_8; r >= RANK_1; --r) {
            out << (r + 1) << " |";
            for (int f = FILE_A; f <= FILE_H; ++f) {
                Square sq = make_square(static_cast<File>(f), static_cast<Rank>(r));
                out << ' ' << PIECE_CHARS[mailbox_[sq]] << " |";
            }
            out << "\n  +---+---+---+---+---+---+---+---+\n";
        }
        out << "    a   b   c   d   e   f   g   h\n";
        out << "Side: " << (side_to_move_ == WHITE ? "White" : "Black")
            << " | Castling: "
            << ((castling_rights_ & WK) ? "K" : "")
            << ((castling_rights_ & WQ) ? "Q" : "")
            << ((castling_rights_ & BK) ? "k" : "")
            << ((castling_rights_ & BQ) ? "q" : "")
            << (castling_rights_ == CASTLE_NONE ? "-" : "")
            << " | EP: " << square_to_str(en_passant_sq_)
            << " | Halfmove: " << halfmove_clock_
            << " | Fullmove: " << fullmove_number_ << "\n";
        return out.str();
    }

    void print() const {
        std::cout << to_str();
    }

private:
    static constexpr char PIECE_CHARS[] = "PNBRQKpnbrqk.";

    static constexpr Piece char_to_piece(char ch) {
        for (int p = 0; p < PIECE_NB; ++p) {
            if (PIECE_CHARS[p] == ch) return static_cast<Piece>(p);
        }
        return PIECE_NONE;
    }

    // Square one step behind a pawn that just double-pushed to, or captures en passant on, `sq`.
    // Flipping bit 3 swaps ranks 3 <-> 4 and 5 <-> 6, so one XOR serves both colors.
    static constexpr Square pawn_behind(Square sq) {
        return static_cast<Square>(sq ^ 8);
    }

    // Square of the piece captured by `m` (en passant is the only case where it is not `to`).
    static constexpr Square captured_square(Move m) {
        return m.is_en_passant() ? pawn_behind(m.to()) : m.to();
    }

    // Rook squares for a castling move, relative to the King's home square.
    static constexpr Square castle_rook_from(Move m) {
        return static_cast<Square>(m.flags() == KING_CASTLE ? m.from() + 3 : m.from() - 4);
    }
    static constexpr Square castle_rook_to(Move m) {
        return static_cast<Square>(m.flags() == KING_CASTLE ? m.from() + 1 : m.from() - 1);
    }

    // Only the file matters: the rank is implied by the side to move.
    static constexpr uint64_t en_passant_key(Square sq) {
        return sq == SQUARE_NONE ? 0ULL : ZOBRIST.en_passant_file[square_file(sq)];
    }

    std::array<Bitboard, PIECE_NB> pieces_{};
    std::array<Bitboard, COLOR_NB> color_occ_{};
    Bitboard all_occ_ = 0ULL;
    std::array<Piece, SQUARE_NB> mailbox_{};

    Color side_to_move_ = WHITE;
    uint8_t castling_rights_ = CASTLE_NONE;
    Square en_passant_sq_ = SQUARE_NONE;
    int halfmove_clock_ = 0;
    int fullmove_number_ = 1;
    uint64_t hash_ = 0ULL;
};
