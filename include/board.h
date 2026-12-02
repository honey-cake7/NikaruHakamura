#pragma once

#include "attacks.h"
#include "bitboard.h"
#include "move.h"
#include "types.h"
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

/*
Hybrid Bitboard + Mailbox Board Representation (Phase 4, Step 4.3):
- 12 Piece Bitboards (`pieces_`): fast parallel lookups per piece type & color.
- 3 Occupancy Caches (`color_occ_`, `all_occ_`): instant Magic Bitboard queries.
- 64-Square Mailbox (`mailbox_`): O(1) "what piece is on square sq?" queries.
All three views are kept strictly synchronized by put_piece / remove_piece / move_piece.
*/
class Board {
public:
    Board() { clear(); }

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
    void set_side_to_move(Color c) { side_to_move_ = c; }

    uint8_t castling_rights() const { return castling_rights_; }
    void set_castling_rights(uint8_t rights) { castling_rights_ = rights; }

    Square en_passant_sq() const { return en_passant_sq_; }
    void set_en_passant_sq(Square sq) { en_passant_sq_ = sq; }

    int halfmove_clock() const { return halfmove_clock_; }
    void set_halfmove_clock(int clock) { halfmove_clock_ = clock; }

    int fullmove_number() const { return fullmove_number_; }
    void set_fullmove_number(int num) { fullmove_number_ = num; }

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

    // Verify that bitboards, occupancy caches, and mailbox are 100% synchronized.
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
        return true;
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
        if (side_str == "w")      side_to_move_ = WHITE;
        else if (side_str == "b") side_to_move_ = BLACK;
        else return false;

        // 3. Castling rights
        castling_rights_ = CASTLE_NONE;
        if (castle_str != "-") {
            for (char ch : castle_str) {
                switch (ch) {
                    case 'K': castling_rights_ |= WK; break;
                    case 'Q': castling_rights_ |= WQ; break;
                    case 'k': castling_rights_ |= BK; break;
                    case 'q': castling_rights_ |= BQ; break;
                    default:  return false;
                }
            }
        }

        // 4. En passant target square
        if (ep_str == "-") {
            en_passant_sq_ = SQUARE_NONE;
        } else {
            if (ep_str.size() != 2) return false;
            int ep_file = ep_str[0] - 'a';
            int ep_rank = ep_str[1] - '1';
            if (ep_file < FILE_A || ep_file > FILE_H || ep_rank < RANK_1 || ep_rank > RANK_8) {
                return false;
            }
            en_passant_sq_ = make_square(static_cast<File>(ep_file), static_cast<Rank>(ep_rank));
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

    std::array<Bitboard, PIECE_NB> pieces_{};
    std::array<Bitboard, COLOR_NB> color_occ_{};
    Bitboard all_occ_ = 0ULL;
    std::array<Piece, SQUARE_NB> mailbox_{};

    Color side_to_move_ = WHITE;
    uint8_t castling_rights_ = CASTLE_NONE;
    Square en_passant_sq_ = SQUARE_NONE;
    int halfmove_clock_ = 0;
    int fullmove_number_ = 1;
};
