#pragma once

#include <cstdint>
#include <string>

// A Bitboard is an unsigned 64-bit integer representing an 8x8 chessboard.
// Bit 0 = A1, Bit 7 = H1, Bit 56 = A8, Bit 63 = H8.
using Bitboard = uint64_t;

// Colors
enum Color : uint8_t {
    WHITE = 0,
    BLACK = 1,
    COLOR_NB = 2
};

// Branchless color flip: ~WHITE == BLACK, ~BLACK == WHITE
inline constexpr Color operator~(Color c) {
    return static_cast<Color>(c ^ 1);
}

// Piece types (without color)
enum PieceType : uint8_t {
    PAWN = 0,
    KNIGHT = 1,
    BISHOP = 2,
    ROOK = 3,
    QUEEN = 4,
    KING = 5,
    PIECE_TYPE_NONE = 6,
    PIECE_TYPE_NB = 6
};

// Colored pieces (0..11) for direct array indexing
enum Piece : uint8_t {
    WHITE_PAWN = 0,
    WHITE_KNIGHT = 1,
    WHITE_BISHOP = 2,
    WHITE_ROOK = 3,
    WHITE_QUEEN = 4,
    WHITE_KING = 5,

    BLACK_PAWN = 6,
    BLACK_KNIGHT = 7,
    BLACK_BISHOP = 8,
    BLACK_ROOK = 9,
    BLACK_QUEEN = 10,
    BLACK_KING = 11,

    PIECE_NONE = 12,
    PIECE_NB = 12
};

// Files (Columns A to H: 0 to 7)
enum File : uint8_t {
    FILE_A = 0, FILE_B = 1, FILE_C = 2, FILE_D = 3,
    FILE_E = 4, FILE_F = 5, FILE_G = 6, FILE_H = 7,
    FILE_NB = 8
};

// Ranks (Rows 1 to 8: 0 to 7)
enum Rank : uint8_t {
    RANK_1 = 0, RANK_2 = 1, RANK_3 = 2, RANK_4 = 3,
    RANK_5 = 4, RANK_6 = 5, RANK_7 = 6, RANK_8 = 7,
    RANK_NB = 8
};

// Squares (0 to 63 in Little-Endian Rank-File order)
enum Square : uint8_t {
    A1 =  0, B1 =  1, C1 =  2, D1 =  3, E1 =  4, F1 =  5, G1 =  6, H1 =  7,
    A2 =  8, B2 =  9, C2 = 10, D2 = 11, E2 = 12, F2 = 13, G2 = 14, H2 = 15,
    A3 = 16, B3 = 17, C3 = 18, D3 = 19, E3 = 20, F3 = 21, G3 = 22, H3 = 23,
    A4 = 24, B4 = 25, C4 = 26, D4 = 27, E4 = 28, F4 = 29, G4 = 30, H4 = 31,
    A5 = 32, B5 = 33, C5 = 34, D5 = 35, E5 = 36, F5 = 37, G5 = 38, H5 = 39,
    A6 = 40, B6 = 41, C6 = 42, D6 = 43, E6 = 44, F6 = 45, G6 = 46, H6 = 47,
    A7 = 48, B7 = 49, C7 = 50, D7 = 51, E7 = 52, F7 = 53, G7 = 54, H7 = 55,
    A8 = 56, B8 = 57, C8 = 58, D8 = 59, E8 = 60, F8 = 61, G8 = 62, H8 = 63,
    SQUARE_NONE = 64,
    SQUARE_NB = 64
};

// Helper: Compose Square from File and Rank
inline constexpr Square make_square(File f, Rank r) {
    return static_cast<Square>((r << 3) | f);
}

// Helper: Extract File from Square (sq & 7)
inline constexpr File square_file(Square sq) {
    return static_cast<File>(sq & 7);
}

// Helper: Extract Rank from Square (sq >> 3)
inline constexpr Rank square_rank(Square sq) {
    return static_cast<Rank>(sq >> 3);
}

// Helper: Compose colored piece from Color and PieceType
inline constexpr Piece make_piece(Color c, PieceType pt) {
    return static_cast<Piece>((c * 6) + pt);
}

// Helper: Extract PieceType from colored Piece
inline constexpr PieceType piece_type(Piece p) {
    return static_cast<PieceType>(p % 6);
}

// Helper: Extract Color from colored Piece
inline constexpr Color piece_color(Piece p) {
    return static_cast<Color>(p / 6);
}

// Helper: Convert Square to human-readable string (e.g. E4 -> "e4")
inline std::string square_to_str(Square sq) {
    if (sq >= SQUARE_NONE) return "-";
    char f = 'a' + square_file(sq);
    char r = '1' + square_rank(sq);
    return {f, r};
}
