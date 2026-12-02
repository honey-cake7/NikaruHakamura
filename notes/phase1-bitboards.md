# Phase 1: Bitboards & Bitwise Math

**Source Files**: [`include/types.h`](../include/types.h), [`include/bitboard.h`](../include/bitboard.h)

---

## Step 1.1: Core Types & LERF Board Geometry (`include/types.h`)

### 1. Why Speed & Zero-Cost Abstractions Matter
A chess engine evaluates and searches millions of positions per second. Using classes with heap allocations or `if/else` branches for basic queries stalls the CPU pipeline. Instead, we model squares, colors, and pieces as compact `uint8_t`-backed enums paired with `inline constexpr` bitwise math that compiles down to single CPU instructions.

### 2. LERF (Little-Endian Rank-File) Square Mapping
We map the $8 \times 8$ chessboard into a 64-bit integer (`uint64_t`) from bit `0` (`A1`) to bit `63` (`H8`):

```text
  8 | 56  57  58  59  60  61  62  63    (Rank 8: Black back rank)
  7 | 48  49  50  51  52  53  54  55
  6 | 40  41  42  43  44  45  46  47
  5 | 32  33  34  35  36  37  38  39
  4 | 24  25  26  27  28  29  30  31
  3 | 16  17  18  19  20  21  22  23
  2 |  8   9  10  11  12  13  14  15
  1 |  0   1   2   3   4   5   6   7    (Rank 1: White back rank)
    +--------------------------------
       a   b   c   d   e   f   g   h
```

#### Bitwise Coordinate Formulas
* **Compose Square from `(File, Rank)`**:
  $$\text{Square} = (\text{Rank} \times 8) + \text{File} = (\text{Rank} \ll 3) \mid \text{File}$$
  Here `Rank` is an integer `0..7`, so shifting left by `3` multiplies it by $2^3 = 8$.
  * Example (`E4`): `FILE_E = 4`, `RANK_4 = 3` $\implies (3 \ll 3) \mid 4 = 24 + 4 = 28$.
* **Extract File (`0..7`)**: `sq & 7` (masks the lowest 3 bits: `0b111`).
* **Extract Rank (`0..7`)**: `sq >> 3` (divides by 8, discarding the file bits).

### 3. Branchless Color Inversion & Piece Encoding
* **`Color`**: `WHITE = 0`, `BLACK = 1`. Overloading `~c` returns `static_cast<Color>(c ^ 1)`:
  * `0 ^ 1 = 1` (`WHITE` $\to$ `BLACK`)
  * `1 ^ 1 = 0` (`BLACK` $\to$ `WHITE`)
  * Zero branches—never triggers a CPU branch misprediction!
* **`Piece` (`0..11`)**:
  * White pieces: `0..5` (`WHITE_PAWN`..`WHITE_KING`)
  * Black pieces: `6..11` (`BLACK_PAWN`..`BLACK_KING`)
  * `make_piece(c, pt) = (c * 6) + pt`, `piece_color(p) = p / 6`, `piece_type(p) = p % 6`.

### 4. Key C++ Concepts Learned
* **Why `_NB`?**: `NB` stands for **"NumBer"** (total count of enum elements: `COLOR_NB = 2`, `PIECE_NB = 12`, `SQUARE_NB = 64`). It sizes fixed-length stack arrays cleanly (`Bitboard pieces[PIECE_NB]`) and avoids collisions with variables named `count` or off-by-one confusion with `MAX`.
* **Why `static_cast<Color>(p / 6)`?**: Arithmetic on enums promotes them to `int`, and C++ forbids implicitly converting `int` back to an `enum`. `static_cast` performs a **compile-time** type conversion with **zero runtime instructions** (safer and more searchable than C-style `(Color)(p / 6)`).

---

## Step 1.2: Bitboard Primitives & Hardware CPU Intrinsics (`include/bitboard.h`)

### 1. Header Guards (`#pragma once`)
`#pragma once` tells the preprocessor to include a header file **at most once** per `.cpp` translation unit, preventing `redefinition` errors when multiple headers include `types.h` or `bitboard.h`. It avoids macro-name collisions and compiles faster than traditional `#ifndef` guards.

### 2. Single-Bit Operations & The `1ULL` Trap
```cpp
inline constexpr Bitboard square_bb(Square sq) {
    assert(sq < SQUARE_NB);
    return 1ULL << sq;
}
```
> **Critical C++ Pitfall**: Never write `1 << sq`! Plain `1` is a **signed 32-bit `int`**, so shifting by $\ge 31$ (`H4..H8`) is **Undefined Behavior**. Always use `1ULL` (64-bit unsigned).

* **`get_bit(bb, sq)`**: `(bb & square_bb(sq)) != 0`
* **`set_bit(bb, sq)`**: `bb |= square_bb(sq)` (OR turns a bit on)
* **`clear_bit(bb, sq)`**: `bb &= ~square_bb(sq)` (AND with inverted mask turns a bit off)
* **`toggle_bit(bb, sq)`**: `bb ^= square_bb(sq)` (XOR flips 0 $\leftrightarrow$ 1)

### 3. Hardware CPU Intrinsics (`<bit>` in C++20)
Writing a 64-iteration loop to count bits or find a piece is far too slow. With `-std=c++20` and `-march=native`, `<bit>` maps directly to single-cycle x86-64 instructions:
* **`count_bits(bb)` $\to$ `std::popcount(bb)`**: Compiles to hardware `POPCNT`. Counts all set bits in ~1–3 cycles.
* **`get_lsb(bb)` $\to$ `std::countr_zero(bb)`**: Compiles to hardware `TZCNT` / `BSF`. Counts trailing zeros before the lowest `1` bit, which equals the square index (`0..63`) of the least significant bit. Always assert `bb != 0`.

### 4. Brian Kernighan's `pop_lsb` Trick ($O(1)$ Piece Iteration)
To loop over every piece on a bitboard without visiting empty squares:
```cpp
inline constexpr Square pop_lsb(Bitboard& bb) {
    Square sq = get_lsb(bb);
    bb &= bb - 1;
    return sq;
}
```
**Why `bb & (bb - 1)` clears ONLY the lowest `1` bit**:
Subtracting `1` borrows across all trailing `0`s until the lowest `1` bit, flipping that `1` to `0` and all trailing `0`s to `1`. Bitwise ANDing with the original `bb` preserves every bit above the lowest `1` and zeroes out the lowest `1`:
```text
  bb     = 0101 1000
  bb - 1 = 0101 0111
  ------------------ (&)
  result = 0101 0000   (lowest '1' cleared in 1 cycle!)
```

---

## Step 1.3: Visual Terminal Bitboard Debugger (`include/bitboard.h`)

### Coordinate Orientation Trap
Terminals print **top-to-bottom, left-to-right**, whereas LERF puts `A1 = 0` at the **bottom-left** and `H8 = 63` at the **top-right**.
* Looping `0 -> 63` would print the board upside down (Rank 1 on top).
* To render from White's perspective, `bitboard_to_str(bb)` loops:
  1. **Ranks descending**: `RANK_8 (7)` down to `RANK_1 (0)`
  2. **Files ascending**: `FILE_A (0)` up to `FILE_H (7)`
* Returning a `std::string` from `bitboard_to_str` makes visual layouts both printable (`print_bitboard`) and unit-testable!
