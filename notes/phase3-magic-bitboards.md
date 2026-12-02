# Phase 3: Sliding Piece Attacks (Magic Bitboards)

**Source File**: [`include/attacks.h`](../include/attacks.h)

---

## Why Sliding Pieces Need Magic Bitboards
Rooks, Bishops, and Queens shoot out rays that stop when they hit a blocking piece (`occupancy`). A naive $2^{64}$ lookup table is impossible, and tracing rays during search (~30–50 cycles with branches) is too slow. **Magic Bitboards** compute exact slider attacks in **3–4 CPU instructions ($O(1)$, zero branches)**.

---

## Step 3.1: Blocker Ray Tracing & Mask Computation

### Why Outer Edge Squares Are Excluded ($2^{14} \to 2^{10}$)
Look at a **Rook on `D4`**:

```text
  8 | .  .  . [d8] .  .  .  .     <-- [d8] excluded
  7 | .  .  .  d7  .  .  .  .
  6 | .  .  .  d6  .  .  .  .
  5 | .  .  .  d5  .  .  .  .
  4 |[a4] b4 c4 R  e4 f4 g4 [h4]  <-- [a4], [h4] excluded
  3 | .  .  .  d3  .  .  .  .
  2 | .  .  .  d2  .  .  .  .
  1 | .  .  . [d1] .  .  .  .     <-- [d1] excluded
    +-------------------------
      a  b  c  d  e  f  g  h
```

* On an empty board, `D4` reaches $7 + 7 = 14$ squares ($2^{14} = 16,384$ occupancy states).
* However, look at the endpoint `D8`: whether `D8` is empty or occupied, the Rook's attack ray **stops at `D8` either way** (there is no `D9` behind it!).
* Removing all 4 outer ray endpoints (`D8, D1, A4, H4`) leaves only **10 relevant blocker bits** ($2^{10} = \mathbf{1,024}$ states)—a **$16\times$ memory reduction**!
* **Worst-case sizes**:
  * Rooks: `10` bits (interior), `11` bits (edge), `12` bits (corner like `A1`, max $2^{12} = 4,096$ entries).
  * Bishops: `5`–`9` bits (max $2^9 = 512$ entries; **never** contains any outer-rim square).

### Look-Ahead Loop (`compute_slider_mask`)
Walking `(f, r)` in direction `(df, dr)`, we check both `(f, r)` **and** `(f + df, r + dr)` stay inside `[0..7]`. This stops one step before the edge while correctly keeping inner squares along an edge file (e.g., `A2..A7` for a Rook on `A1` moving North).

---

## Step 3.2: Reference Ray-Casters ("On the Fly")

`rook_attacks_on_the_fly(sq, occ)` and `bishop_attacks_on_the_fly(sq, occ)` walk all 4 rays all the way to the board edge (`0..7`):
1. Add each visited square to `attacks`.
2. If `(occupancy & sq_bit) != 0`, **include that blocker square first**, then `break`!

*Why include the blocker?* If it's an enemy piece, you can capture it; if it's a friendly piece, you defend it (and filter friendly targets out later with `& ~friendly_pieces`). These slow ray-casters serve as the **ground-truth builder and verification oracle** for Magic Bitboards.

---

## Step 3.3: Magic Number Search (`find_magic_number`)

### 1. How Magic Multiplication Packs Scattered Bits
Intersecting `occupancy & mask` leaves up to 10–12 scattered bits inside a 64-bit integer. Multiplying `blockers * magic` sums shifted copies of `blockers` for every `1` bit in `magic`. A valid `magic` packs those scattered bits cleanly into the **top $k$ bits** (`63 .. 64-k`), so right-shifting turns them into a dense array index:
$$\text{index} = \frac{(\text{blockers} \times \text{magic}) \gg (64 - \text{relevant\_bits})}{}$$

### 2. Constructive vs. Destructive Collisions
* **Constructive collision (ALLOWED)**: Two different blocker subsets map to the same `index`, and both produce the **exact same attack bitboard** (e.g., if `D5` is occupied, `D6` and `D7` don't change the Rook's attacks).
* **Destructive collision (REJECTED)**: Two subsets map to the same `index` but require **different** attack bitboards.

### 3. Search Optimizations
* **`set_occupancy(index, bits, mask)`**: Enumerates all $2^k$ subsets of `mask`.
* **Sparse `XorShift64` (`next() & next() & next()`)**: Averages ~8 set bits per 64-bit candidate, preventing carry-bit collisions.
* **Top-byte pre-filter**: Rejects candidates where `(mask * magic)` has fewer than 6 set bits in the top byte.
* **Epoch stamping (`seen_epoch[idx] == epoch`)**: Increments a `uint32_t epoch` instead of clearing a 4096-entry array on every failed trial.
* **Verified Result**: All 128 collision-free magic numbers (64 Rook + 64 Bishop) are discovered and verified in **~136 ms**.

---

## Step 3.4: $O(1)$ Magic Attack Lookups

### Table Layout (`SliderTables`)
Constructed once before `main()` in static storage (zero heap allocations):
* `rook_attacks[64][4096]` $\to 2\text{ MB}$
* `bishop_attacks[64][512]` $\to 256\text{ KB}$

### Runtime Lookup (3 Instructions + 1 Array Read)
```cpp
inline Bitboard rook_attacks(Square sq, Bitboard occupancy) {
    const MagicEntry& m = detail::SLIDER_TABLES.rook_magics[sq];
    return detail::SLIDER_TABLES.rook_attacks[sq][((occupancy & m.mask) * m.magic) >> m.shift];
}

inline Bitboard queen_attacks(Square sq, Bitboard occupancy) {
    return rook_attacks(sq, occupancy) | bishop_attacks(sq, occupancy);
}
```
Verified across all **102,400 Rook states** and **5,248 Bishop states** (107,648 configurations total) with random off-mask board noise—matching the reference ray-casters bit-for-bit.
