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

---

## Project Structure

```text
NikaruHakamura/
├── CMakeLists.txt       # CMake C++20 build configuration (-O3 -march=native -flto)
├── Makefile             # GNU Make targets (release / debug / clean)
├── include/
│   ├── types.h          # Core chess types & LERF square geometry
│   └── bitboard.h       # Bitboard operations, C++20 intrinsics & ASCII visualizer
└── src/                 # Engine source files
```

---

## Building & Running Tests

**Prerequisites**: GCC/G++ (C++20) or Clang, GNU Make or CMake.

### Build with Make
```powershell
make release    # Optimized build (-O3 -march=native -flto)
make debug      # Debug symbols build (-g -O0)
make clean      # Remove build artifacts
```

### Compiling Standalone Unit Tests
```powershell
g++ -std=c++20 -O3 -march=native -Wall -Wextra -Wpedantic -Iinclude tests/test_bitboard.cpp -o test_bitboard.exe
.\test_bitboard.exe
```
