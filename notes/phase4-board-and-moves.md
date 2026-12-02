# Phase 4: Board State, FEN & Move Representation

**Source Files**: [`include/move.h`](../include/move.h), [`include/board.h`](../include/board.h)

---

## Step 4.1: 16-Bit Packed `Move` Representation (`include/move.h`)

### 1. Why Pack an Entire Chess Move into 2 Bytes (`uint16_t`)?
In search, the engine generates millions of move lists on the stack and stores a `best_move` inside millions of Transposition Table entries.
* A bulky `struct Move` with separate fields (`from`, `to`, `piece`, `captured`, booleans) takes **8–12 bytes**.
* Every chess move only needs **3 small numbers**:
  1. `from`: source square (`0..63` = **6 bits**, since $2^6 = 64$)
  2. `to`: target square (`0..63` = **6 bits**)
  3. `flags`: move type (`0..15` = **4 bits**)
* $6 + 6 + 4 = \mathbf{16\text{ bits}}$ (**2 bytes** total)! That fits 4 moves into one 64-bit CPU register and shrinks a 256-move list to ~516 bytes.

### 2. Bit Layout & Packing Math
```text
 15 14 13 12 | 11 10  9  8  7  6 |  5  4  3  2  1  0
[   FLAGS   ]|[    TO SQUARE    ]|[   FROM SQUARE   ]
  (4 bits)         (6 bits)            (6 bits)
```
* **Pack**: `from | (to << 6) | (flags << 12)`
* **Unpack `from()`**: `data_ & 0x3F` (`0x3F = 0b111111`, masks bottom 6 bits)
* **Unpack `to()`**: `(data_ >> 6) & 0x3F`
* **Unpack `flags()`**: `data_ >> 12`

#### Example: `e2 → e4` (`DOUBLE_PAWN_PUSH`)
* `from = E2 = 12` (`001100`), `to = E4 = 28` (`011100`), `flags = 1` (`0001`)
* Packed 16-bit value: `[0001] [011100] [001100]`

### 3. The Clever 4-Bit `MoveFlag` Bit Layout
```text
Bit 3 (0x8 = 1000): Promotion bit (1 = promotion)
Bit 2 (0x4 = 0100): Capture bit   (1 = capture)
Bits 1..0 (0x3):    Promotion piece offset (0=Knight, 1=Bishop, 2=Rook, 3=Queen)
```

| Flag | Decimal | Binary | Meaning |
| :--- | :---: | :---: | :--- |
| `QUIET` | `0` | `0000` | Normal non-capture move |
| `DOUBLE_PAWN_PUSH` | `1` | `0001` | Pawn advances 2 squares (sets EP square) |
| `KING_CASTLE` | `2` | `0010` | Short castle (`O-O`) |
| `QUEEN_CASTLE` | `3` | `0011` | Long castle (`O-O-O`) |
| `CAPTURE` | `4` | `0100` | Normal capture (`& 0x4` is true) |
| `EN_PASSANT` | `5` | `0101` | En passant capture (`& 0x4` is true!) |
| `PROMO_KNIGHT..PROMO_QUEEN` | `8..11` | `1000..1011` | Quiet pawn promotions (`& 0x8` is true) |
| `PROMO_*_CAPTURE` | `12..15` | `1100..1111` | Capture + promotion (`& 0x8` AND `& 0x4` both true!) |

* **`is_capture()`**: `(flags() & 0x4) != 0` — catches normal captures, en passant, AND capture-promotions in 1 instruction!
* **`is_promotion()`**: `(flags() & 0x8) != 0` — catches all 8 promotion types.
* **`promotion_type()`**: `static_cast<PieceType>((flags() & 0x3) + KNIGHT)` — maps `0..3` directly to `KNIGHT (1)..QUEEN (4)` with zero `switch` statements.
* **`MOVE_NONE = 0`**: Since a piece can never move from `A1 (0)` to `A1 (0)`, raw value `0` safely represents "no move" (UCI `"0000"`).

---

## Step 4.2: Zero-Allocation Stack `MoveList` (`include/move.h`)

### 1. Why `std::vector<Move>` Is Banned in Search
Calling `std::vector` at millions of search nodes per second triggers heap allocations (`new`/`malloc`), buffer reallocations, and `free()` overhead on every node.
Instead, `MoveList` uses a fixed stack array + counter:
* `std::array<Move, 256> moves_{}` + `int count_ = 0;`
* **Total size**: **516 bytes** (lives completely inside L1 data cache, allocates in 1 stack-pointer instruction).
* **`clear()`**: Just sets `count_ = 0`—zero memory wiping.
* **Why `MAX_MOVES = 256`?** The highest known number of legal moves in any reachable chess position is **218** (the 9-Queen position), so `256` never overflows.
* Exposes `begin()` / `end()` and `operator[]` for range-based loops (`for (Move m : list)`) and in-place sorting/swapping in Phase 9.

### 2. Key C++ Concepts: `assert` vs. `static_assert` & `-DNDEBUG`
* **`assert(condition)` (`<cassert>`)**: Runtime safety alarm during development/debug builds (crashes immediately with exact file & line number if violated).
  * In `Makefile` `RELEASE_FLAGS`, **`-DNDEBUG`** tells the preprocessor to **strip every `assert` completely**—giving **0 CPU overhead** in release builds!
  * *Rule*: Never put side effects inside `assert(...)`, or they disappear when `-DNDEBUG` is active.
* **`static_assert(condition, msg)`**: Checked at **compile time** by `g++` (e.g., `static_assert(sizeof(Move) == 2)` refuses to compile if `Move` ever grows past 2 bytes).

---

## Step 4.3: Hybrid `Board` Representation & Occupancy Cache (`include/board.h`)

### 1. Why Store Bitboards, Occupancy Caches, AND a Mailbox?
A chess engine constantly asks two opposite queries:
1. *"Where are all White Bishops?"* $\to$ **Bitboards** answer in 1 read.
2. *"Which piece is standing on `e4` (so I know what got captured)?"* $\to$ Without a mailbox, you'd have to scan up to 6 enemy bitboards one by one!

So `Board` keeps **three strictly synchronized views**:
* **`pieces_[12]`** (96 bytes): One bitboard per colored piece (`WHITE_PAWN`..`BLACK_KING`).
* **`color_occ_[2]` & `all_occ_`** (24 bytes): Cached White, Black, and All-piece bitboards for instant Magic Bitboard lookups.
* **`mailbox_[64]`** (64 bytes): Instant $O(1)$ square-to-piece lookup (`board.piece_at(sq)`).

### 2. Synchronization Primitives & Game State
* **`put_piece(p, sq)`**, **`remove_piece(sq)`**, **`move_piece(from, to)`**: Always update `pieces_`, `color_occ_`, `all_occ_`, and `mailbox_` together using bitwise `|` / `^`.
* **`verify_consistency()`**: Debug invariant checker proving `mailbox_`, `pieces_`, and occupancy caches match 100% with zero overlapping colors.
* **Game State Fields**: `side_to_move_`, `castling_rights_` (4-bit `WK | WQ | BK | BQ`), `en_passant_sq_`, `halfmove_clock_`, `fullmove_number_`.

### 3. Check & Attack Detection (`is_square_attacked` & `is_in_check`)
Connects Phases 2 & 3 directly to the board:
1. Checks cheap Leapers first (using Pawn reverse-attack symmetry `pawn_attacks(~attacker, sq)`).
2. Checks diagonal sliders (`BISHOP | QUEEN`) with `bishop_attacks(sq, all_occ_)`.
3. Checks orthogonal sliders (`ROOK | QUEEN`) with `rook_attacks(sq, all_occ_)`.

---

## Step 4.4: FEN Parser & Serializer (`include/board.h`)

### The 6 Fields of FEN (Forsyth–Edwards Notation)
```text
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1
```
1. **Piece Placement**: Rank `8` down to Rank `1` (`/` separator), File `a` to `h` (`PNBRQK` = White, `pnbrqk` = Black, `1..8` = consecutive empty squares).
2. **Side to Move**: `w` or `b`.
3. **Castling Rights**: Subset of `KQkq`, or `-`.
4. **En Passant Target Square**: Algebraic square (`e3`, `d6`) or `-`.
5. **Halfmove Clock**: Plies since last pawn push or capture (50-move rule).
6. **Fullmove Number**: Starts at `1`, increments after Black moves.

* **`load_fen(fen)`**: Supports `"startpos"` alias and optional 4-field EPDs, rejects malformed FENs cleanly, and populates all board structures.
* **`to_fen()`**: Serializes the board back to canonical FEN—essential for round-trip verification (`load_fen(fen) -> to_fen() == fen`), Phase 5 undo-stack checks, and Phase 11 UCI `position fen ...`.
