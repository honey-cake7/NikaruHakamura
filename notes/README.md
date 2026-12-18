# NikaruHakamura — Engine Study Notes

Personal, detailed study notes documenting every concept, mathematical trick, C++20 technique, and architectural decision built across each phase of **NikaruHakamura**.

---

## Table of Contents

1. **[Phase 1: Bitboards & Bitwise Math](phase1-bitboards.md)**
   - Core types (`Color`, `PieceType`, `Piece`, `Square`), `_NB` convention, `static_cast`
   - LERF board mapping, `make_square` / `square_file` / `square_rank`
   - Bitwise primitives, `1ULL` rule, `#pragma once`, C++20 intrinsics (`std::popcount`, `std::countr_zero`)
   - Kernighan's `pop_lsb` trick (`bb &= bb - 1`) & ASCII terminal board printer
2. **[Phase 2: Leaper Attacks (Knights, Kings, Pawns)](phase2-leaper-attacks.md)**
   - Leapers vs. Sliders & compile-time (`consteval`) lookup tables
   - `bb << 8` (bit-position shift) vs. `r << 3` (integer multiplication)
   - File-wrap protection masks (`NOT_A_FILE`, `NOT_H_FILE`, `NOT_AB_FILE`, `NOT_GH_FILE`), `&` vs. `|=`
   - King 3-wide horizontal strip trick & Pawn reverse-attack symmetry
   - Time & Space Complexity analysis
3. **[Phase 3: Sliding Piece Attacks (Magic Bitboards)](phase3-magic-bitboards.md)**
   - Blocker masks & why outer ray endpoints drop out ($2^{14} \to 2^{10}$)
   - Reference ray-casters (`attacks_on_the_fly`) & including the first blocker
   - Magic multiplication (`(occ * magic) >> shift`), constructive vs. destructive collisions
   - `XorShift64` sparse PRNG search, epoch stamping & $O(1)$ lookup tables (`2.25 MB` static storage)
4. **[Phase 4: Board State, FEN & Move Representation](phase4-board-and-moves.md)**
   - 16-bit packed `Move` (`from`, `to`, clever 4-bit `MoveFlag` layout, `MOVE_NONE`)
   - Zero-allocation stack `MoveList` (`516` bytes, `256` cap vs. 218 max legal moves, `assert` & `-DNDEBUG`)
   - Hybrid `Board` (`pieces_[12]` + occupancy caches + `mailbox_[64]`) & `is_square_attacked`
   - FEN parser (`load_fen`) & serializer (`to_fen`)
5. **[Phase 5: Make / Unmake Moves & Zobrist Hashing](phase5-make-unmake-zobrist.md)**
   - Zobrist keys (792 facts), why XOR, incremental hash vs. `compute_hash()`, collisions
   - `make_move()` order of operations, pseudo-legal vs. legal, castling through check
   - `sq ^ 8` en passant trick & branchless `CASTLING_MASKS[from] & CASTLING_MASKS[to]`
   - 16-byte `UndoInfo`, `unmake_move()` & copy-make vs. make/unmake measurement

---

## Implemented Engine Modules So Far

| File | Responsibility | Key Exports |
| :--- | :--- | :--- |
| [`include/types.h`](../include/types.h) | Core enums & LERF geometry | `Bitboard`, `Color`, `PieceType`, `Piece`, `Square`, `make_square`, `square_file`, `square_rank` |
| [`include/bitboard.h`](../include/bitboard.h) | 64-bit primitives & debugger | `square_bb`, `get_bit`, `set_bit`, `clear_bit`, `toggle_bit`, `count_bits`, `get_lsb`, `pop_lsb`, `print_bitboard` |
| [`include/attacks.h`](../include/attacks.h) | Compile-time Leapers & Magic Sliders | `knight_attacks`, `king_attacks`, `pawn_attacks`, `rook_attacks`, `bishop_attacks`, `queen_attacks` |
| [`include/move.h`](../include/move.h) | 2-byte `Move` & stack `MoveList` | `MoveFlag`, `Move`, `MOVE_NONE`, `MoveList` |
| [`include/zobrist.h`](../include/zobrist.h) | Compile-time Zobrist keys | `ZobristKeys`, `ZOBRIST` |
| [`include/board.h`](../include/board.h) | Hybrid board state, attacks, FEN & make/unmake | `CastlingRight`, `STARTPOS_FEN`, `UndoInfo`, `Board`, `is_square_attacked`, `is_in_check`, `hash`, `make_move`, `unmake_move`, `load_fen`, `to_fen` |
