# Phase 2: Leaper Attacks (Knights, Kings, Pawns)

**Source File**: [`include/attacks.h`](../include/attacks.h)

---

## Core Concept: Leapers vs. Sliders

In chess programming, pieces fall into two categories based on whether another piece can stand **between** them and their target square:
1. **Leapers (Knight, King, Pawn captures)**: Move in a single fixed step with **zero intermediate squares**. Nothing can block them, so their attack pattern depends **only on their starting square** (`attacks(sq)`).
2. **Sliders (Rook, Bishop, Queen)**: Slide along variable-length rays that can be blocked (`attacks(sq, occupancy)` $\to$ Phase 3).

Because Leaper attacks never depend on blockers, we precompute all 64 attack bitboards at **compile time** using C++20 `consteval`, baking tiny lookup tables directly into the executable with **zero runtime startup cost**.

---

## Crucial Distinction: `r << 3` vs. `bb << 8`

* **In `types.h` (`(r << 3) | f`)**: `r` is a rank number (`0..7`). Shifting left by `3` multiplies the integer by $2^3 = 8$.
* **In `attacks.h` (`bb << 8`)**: `bb` is a bitboard (`1ULL << sq`), where the square is stored as the **bit position (exponent)** $2^{\text{sq}}$. Shifting `bb` left by $N$ **adds $N$ to the square index**:
  $$\text{bb} \ll N = (1\text{ULL} \ll \text{sq}) \ll N = 1\text{ULL} \ll (\text{sq} + N)$$
  * `bb << 3` moves a piece 3 files East (`A1` $\to$ `D1`).
  * `bb << 8` moves a piece 1 rank North (`A1` $\to$ `A2`).

---

## Step 2.1: Precomputed Knight Attack Table

### 1. The 8 L-Shaped Bit Offsets
In LERF (`+8` = North, `-8` = South, `+1` = East, `-1` = West):
* 2 North, 1 East / West: `bb << 17`, `bb << 15`
* 1 North, 2 East / West: `bb << 10`, `bb << 6`
* 1 South, 2 East / West: `bb >> 6`, `bb >> 10`
* 2 South, 1 East / West: `bb >> 15`, `bb >> 17`

### 2. The File-Wrap Bug & Edge Masks (`&` vs. `|=`)
A 64-bit integer is a 1D sequence of bits where bit `7` (`H1`) sits directly before bit `8` (`A2`). Shifting a Knight on `H1` by `<< 17` lands on bit `24` (`A4`)—wrapping illegally across the right edge!

To block wraps, we mask destination bits with `&` (bitwise AND = filter) and combine valid jumps with `|=` (bitwise OR = set union):
```cpp
// Moved 1 file East -> cannot land on File A
attacks |= (bb << 17) & NOT_A_FILE;
attacks |= (bb >> 15) & NOT_A_FILE;
// Moved 1 file West -> cannot land on File H
attacks |= (bb << 15) & NOT_H_FILE;
attacks |= (bb >> 17) & NOT_H_FILE;
// Moved 2 files East -> cannot land on File A or B
attacks |= (bb << 10) & NOT_AB_FILE;
attacks |= (bb >> 6)  & NOT_AB_FILE;
// Moved 2 files West -> cannot land on File G or H
attacks |= (bb << 6)  & NOT_GH_FILE;
attacks |= (bb >> 10) & NOT_GH_FILE;
```
*(Rank overflows off the top/bottom shift harmlessly out of the `uint64_t` into `0`.)*

### 3. Complexity
* **Runtime Lookup (`knight_attacks(sq)`)**: **$O(1)$** (1 array read). Filtering friendly pieces (`knight_attacks(sq) & ~friendly`) is also $O(1)$.
* **Precomputation**: $0$ runtime cost (`consteval`).
* **Space**: $64 \times 8\text{ bytes} = \mathbf{512\text{ bytes}}$ (fits inside L1 cache).

---

## Step 2.2: Precomputed King Attack Table

### The 3-Wide Horizontal Strip Trick
Instead of 8 shifts and 6 masks, King attacks use **4 shifts + 2 masks**:

```text
  Rank 5:  [C5] [D5] [E5]   <-- Step 2: Shift the 3-wide row UP (+8)
  Rank 4:  [C4]  K   [E4]   <-- Step 1: Left (-1) and Right (+1) neighbors
  Rank 3:  [C3] [D3] [E3]   <-- Step 2: Shift the 3-wide row DOWN (-8)
```

```cpp
Bitboard attacks = ((bb << 1) & NOT_A_FILE) | ((bb >> 1) & NOT_H_FILE);
bb |= attacks;
attacks |= (bb << 8) | (bb >> 8);
```
* Because `attacks` starts with only `[C4, E4]` (not `K`), and shifting `bb` up/down moves `K` onto `D5` and `D3`, the King's own square (`D4`) automatically stays `0`!
* **Note on Castling**: Castling is a board-state rule (depends on rights, empty squares, and check safety), so it is implemented in **Phases 4–5**, not in `KING_ATTACKS`.

---

## Step 2.3: Precomputed Pawn Attack Tables (`PAWN_ATTACKS[2][64]`)

### 1. Color Asymmetry & Attacks vs. Pushes
Unlike Knights and Kings, Pawns are directional:
* **White** attacks North-East (`<< 9 & NOT_A_FILE`) and North-West (`<< 7 & NOT_H_FILE`).
* **Black** attacks South-East (`>> 7 & NOT_A_FILE`) and South-West (`>> 9 & NOT_H_FILE`).

`PAWN_ATTACKS` stores **diagonal captures only** (never forward pushes), because forward pushes cannot capture or give check to an enemy King. *(En Passant is board-state dependent and implemented in Phases 4–5.)*

### 2. The Reverse-Attack Symmetry Trick
To test whether square `sq` is attacked by any White Pawn without looping over every pawn:
```cpp
bool attacked_by_white_pawn = (pawn_attacks(BLACK, sq) & white_pawns) != 0;
```
Looking backwards from `sq` using the **opposite color's** pawn attack mask checks all attackers in **$O(1)$**!
