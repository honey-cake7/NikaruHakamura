# NikaruHakamura

A modern, zero-heap-allocation bitboard chess engine built from scratch in **C++20**, designed for high performance and clean, modular architecture.

---

## Current Architecture & Implemented Modules

### 1. Core Types & Board Geometry ([`include/types.h`](include/types.h))
- **64-bit Bitboards**: `Bitboard` (`uint64_t`) representing the 64-square board.
- **LERF Mapping**: Little-Endian Rank-File square indexing (`A1 = 0`, `H1 = 7`, `A8 = 56`, `H8 = 63`).
- **Core Enums**:
  - `Color` (`WHITE`, `BLACK`) with branchless `~` inversion (`c ^ 1`).
  - `PieceType` (`PAWN` through `KING`) and `Piece` (`WHITE_PAWN` through `BLACK_KING`).
  - `File` (`FILE_A..FILE_H`), `Rank` (`RANK_1..RANK_8`), and `Square` (`A1..H8`).
- **Zero-Cost Helpers**: `constexpr` functions for square/piece composition and coordinate conversion (`make_square`, `square_file`, `square_rank`, `make_piece`, `piece_type`, `piece_color`, `square_to_str`).

### 2. Bitboard Primitives & Hardware Intrinsics ([`include/bitboard.h`](include/bitboard.h))
- **Single-Bit Operations**: Safe 64-bit masks (`square_bb`), `get_bit`, `set_bit`, `clear_bit`, and `toggle_bit`.
- **Hardware CPU Intrinsics (`<bit>`)**:
  - `count_bits`: Uses `std::popcount` (compiles to hardware `popcnt`).
  - `get_lsb`: Uses `std::countr_zero` (compiles to hardware `tzcnt` / `bsf`).
  - `pop_lsb`: $O(1)$ destructive LSB extraction using Brian Kernighan's trick (`bb &= bb - 1`).
- **Visual Bitboard Debugger**: `bitboard_to_str` and `print_bitboard` render any 64-bit bitboard as an $8 \times 8$ ASCII board (Rank 8 down to Rank 1) with hex summary.

### 3. Attack Generation ([`include/attacks.h`](include/attacks.h))
- **Leapers**: Compile-time (`consteval`) Knight, King, and Pawn attack tables.
- **Sliders**: Magic Bitboards giving $O(1)$ `rook_attacks`, `bishop_attacks`, and `queen_attacks` from ~2.25 MB of static tables.

### 4. Moves ([`include/move.h`](include/move.h))
- **`Move`**: Packed into 16 bits (`from`, `to`, 4-bit `MoveFlag`), with UCI output.
- **`MoveList`**: Fixed-size stack container for up to 256 moves, with no heap allocation.

### 5. Board State ([`include/board.h`](include/board.h))
- **Hybrid Representation**: 12 piece bitboards, occupancy caches, and a 64-square mailbox kept in sync.
- **Attack Queries & FEN**: `is_square_attacked`, `is_in_check`, `load_fen`, and `to_fen`.
- **Make / Unmake**: `make_move()` plays any pseudo-legal move and reports its legality; `unmake_move()` restores the exact previous state from a 16-byte `UndoInfo`.

### 6. Zobrist Hashing ([`include/zobrist.h`](include/zobrist.h))
- **Compile-Time Keys**: 792 fixed random 64-bit keys for pieces, castling rights, en passant file, and side to move.
- **Incremental Hash**: `Board::hash()` is updated with a few XORs per move instead of rescanning the board.

---

## Project Structure

```text
NikaruHakamura/
├── CMakeLists.txt       # CMake C++20 build configuration (-O3 -march=native -flto)
├── Makefile             # GNU Make targets (release / debug / clean)
├── include/
│   ├── types.h          # Core chess types & LERF square geometry
│   ├── bitboard.h       # Bitboard operations, C++20 intrinsics & ASCII visualizer
│   ├── attacks.h        # Leaper tables & Magic Bitboard slider attacks
│   ├── move.h           # 16-bit Move & stack MoveList
│   ├── zobrist.h        # Compile-time Zobrist hash keys
│   └── board.h          # Board state, FEN, make_move / unmake_move
├── notes/               # Detailed study notes for each phase
└── src/                 # Engine source files
```

---

## Building & Running Tests

**Prerequisites**: GCC/G++ (C++20) or Clang, GNU Make or CMake.

### Build with Make
On Windows with WinLibs/MinGW-w64, the command is `mingw32-make`:
```powershell
mingw32-make release    # Optimized build (-O3 -march=native -flto) -> build/nikaru.exe
mingw32-make debug      # Debug symbols build (-g -O0) -> build/nikaru-debug.exe
mingw32-make clean      # Remove build artifacts
```
On Linux or macOS, use `make` with the same targets.

### Compiling Standalone Unit Tests
```powershell
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Wpedantic -Iinclude tests/test_bitboard.cpp -o test_bitboard.exe
.\test_bitboard.exe
```
