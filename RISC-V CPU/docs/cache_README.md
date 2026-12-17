# Data Cache

The single-cycle CPU's data memory is replaced by a **data cache** in front of a block-based **main memory**. Two caches were built and compared at the same
capacity (256 bytes):

- `dm_cache` — direct-mapped (1-way)
- `sa2_cache` — 2-way set-associative with LRU replacement (used in `top.sv`)

Both use **write-back** and **write-allocate**, and both pass all official tests.

---

## Organisation

Notation follows Harris & Harris, *Digital Design and Computer Architecture, RISC-V Edition*, Section 8.3.

|                    | Direct-mapped | 2-way set-associative |
|--------------------|:-------------:|:---------------------:|
| Capacity C         | 256 B (64 words) | 256 B (64 words) |
| Block size b       | 16 B (4 words) | 16 B (4 words) |
| Ways N             | 1 | 2 |
| Sets S             | 16 | 8 |
| Blocks B = S × N   | 16 | 16 |
| Replacement        | — (one place per block) | LRU (one use bit per set) |

### Address split (17-bit data address)

```
Direct-mapped:  | tag [16:8] | set [7:4] | offset [3:0] |
2-way:          | tag [16:7] | set [6:4] | offset [3:0] |
```

- **offset** — byte within the 16-byte block (block offset [3:2] + byte offset [1:0])
- **set** — which row of the cache to look in
- **tag** — stored and compared to check that the line holds the requested block

Each line stores a **valid** bit, a **dirty** bit, the **tag** and the 128-bit **data** block.

---

## Policies

| Situation | Policy |
|---|---|
| Store hit | **Write-back**: write the cache line only and set `dirty = 1` |
| Store miss | **Write-allocate**: fetch the block from main memory, then write into it |
| Load miss | Fetch the block into the cache (`dirty = 0`) |
| Evicting a line | If it is valid **and** dirty, write it back to main memory at its **old** address (stored tag) |
| Choosing a victim (2-way) | An empty way if there is one, otherwise the **least recently used** way |

**Miss timing.** Main memory reads are asynchronous, so a miss is serviced in the same cycle: the new block is read and, if needed, the dirty victim is written back at the same clock edge (separate read and write addresses). The CPU never stalls. The benefit of the cache is therefore shown by hit/miss counts and memory traffic, not by cycle counts.

---

## Structure

```
              CPU side                        memory side
 ALUout ──────► addr        ┌───────────┐  mem_raddr ──► raddr   ┌─────────────┐
 rd2 ─────────► WriteData   │           │  mem_rdata ◄── rdata   │             │
 MemWrite ────► MemWrite    │ sa2_cache │  mem_we ─────► we      │ main_memory │
 MemRead ─────► MemRead     │ (cache)   │  mem_waddr ──► waddr   │  (mainmem)  │
 instr[14:12] ► funct3      │           │  mem_wdata ──► wdata   │             │
 readData ◄─── ReadData     └───────────┘                        └─────────────┘
 cache_hit ◄── hit
```

The CPU side of the cache has the same signals as the old `data_memory`, plus `MemRead` (`ResultSrc == 2'b01`) so that only real loads allocate lines. Cache sizes are set once in `top.sv` and passed to both modules.

| File | Purpose |
|---|---|
| `rtl/main_memory.sv` | 128 KB backing memory. Moves whole 16-byte blocks: async read (fill), clocked write (write-back). Loads `data.hex` at `0x10000` |
| `rtl/dm_cache.sv` | Direct-mapped cache |
| `rtl/sa2_cache.sv` | 2-way set-associative cache with LRU |
| `rtl/dm_cache_wrap.sv`, `rtl/sa2_cache_wrap.sv` | Test-only wrappers: cache + main memory, exposing write-back signals |
| `rtl/top.sv` | Uses `sa2_cache` + `main_memory` in place of `data_memory`; also holds the hit/miss counters |
| `rtl/data_memory.sv` | Original cache-free data memory (kept for reference and the no-cache CPU) |

### Inside the cache

1. Split the address into tag, set and offset.
2. **Hit check** — direct-mapped: `valid[set] && tags[set] == tag`;
   2-way: compare both ways, `hit = hit0 || hit1`.
3. **Block select** — the cached line on a hit, otherwise the block from main memory.
4. **Load** — pick 1, 2 or 4 bytes at `offset` and sign- or zero-extend using `funct3`
   (`lb`, `lh`, `lw`, `lbu`, `lhu`).
5. **Store merge** — insert `sb`/`sh`/`sw` data into the block at `offset`.
6. **Write-back** — if the victim line is valid and dirty, send it to its old address.
7. **Clock edge** — on a miss fill the line (tag, valid, data); on a store write the
   merged block and set dirty; (2-way) mark the other way as least recently used.

---

## Testing

| Test | Result | What it checks |
|---|---|---|
| `main_memory_tb.cpp` | 7 / 7 | Preload, block read/write, neighbours unchanged, write enable, clock edge, read + write in the same cycle |
| `dm_cache_wrap_tb.cpp` | 13 / 13 | Miss then hit, whole-block fetch, all load sizes and signs, store merge, write-allocate, write-back to the old address, no write-back for clean or empty lines, textbook Examples 8.7, 8.9, 8.12 |
| `sa2_cache_wrap_tb.cpp` | 16 / 16 | As above (conflict addresses 128 bytes apart), plus empty way filled first, Example 8.8, Example 8.10 (LRU), LRU updated on hits |
| Official CPU tests (`integration_tb`) | 14 / 14 | All programs give the same `a0` with either cache |

The cache tests were checked by deliberately breaking the caches. Each bug was caught: write-back of the new instead of the old block, write-back to the new tag's address, missing dirty check, wrong sign extension, load misses marked dirty, and a reversed LRU update.

The caches are tested together with the real `main_memory` (through the wrappers); `main_memory` was verified on its own first.

---

## Results

Hit/miss counters in `top.sv` (simulation only, cache branch only) count every load and store and print a summary when the simulation ends. Results for the official PDF test (`5_pdf.s` with `gaussian.mem`):

| Cache (256 B, 16-byte blocks) | Accesses | Hits | Misses | Hit rate | Write-backs |
|---|---:|---:|---:|---:|---:|
| Direct-mapped (16 × 1) | 46,600 | 43,161 | 3,439 | 92.62% | 1,569 |
| 2-way, LRU (8 × 2) | 46,600 | 45,076 | **1,524** | **96.73%** | **547** |

The 46,600 accesses match the program: 256 stores in `init`, 15,363 × 3 accesses in `build` (load data, load bin, store bin) and 255 loads in `display`.

**Why the hit rate is high.** The data array is read byte by byte in order, so each 16-byte block gives one miss followed by 15 hits (spatial locality). The 256 bins are reused constantly (temporal locality).

**Why 2-way misses less.** The 256 bins alone fill the whole 256-byte cache, so every new data block must evict something. In the direct-mapped cache it always evicts the
bin block in its set — often a busy, dirty one — which then has to be written back and fetched again. With two ways and LRU, the data block usually evicts a rarely used bin
block instead, so the busy bins stay cached. Misses drop by 56% and write-backs by 65% (conflict misses, Harris & Harris p. 517).

**Lower bound.** Every data block must be fetched at least once: 15,363 / 16 ≈ 961 blocks, plus 16 bin blocks ≈ **977 compulsory misses**. The 2-way cache (1,524) is much closer to this than the direct-mapped cache (3,439).

**Memory traffic.** With the 2-way cache, 46,600 CPU accesses became 1,524 block fetches and 547 block write-backs.

### Across data files

Same program (`5_pdf.s`), same 256-byte caches, three input data files:

| Data | Cache | Misses | Hit rate | Write-backs |
|---|---|---:|---:|---:|
| Gaussian | Direct-mapped | 3,439 | 92.62% | 1,569 |
| Gaussian | 2-way | 1,524 | 96.73% | 547 |
| Noisy | Direct-mapped | 7,970 | 89.66% | 3,928 |
| Noisy | 2-way | 3,027 | 96.07% | 1,416 |
| Triangle | Direct-mapped | 9,325 | 92.15% | 4,420 |
| Triangle | 2-way | 4,092 | 96.55% | 1,613 |

The 2-way cache cuts misses by 56–62% and write-backs by 63–65% on every file, and its hit rate stays at 96–97% regardless of the data. The direct-mapped hit rate varies more (89.7–92.6%) because its conflict misses depend on how many bin blocks are in active use.
`a0` is identical for both caches (15363, 25513, 39404). The screenshots are attached in the Appendix below.

### Average memory access time (estimate)

AMAT = hit time + miss rate × miss penalty (Harris & Harris, Eq. 8.2), assuming a 1-cycle hit and a 100-cycle miss as in Example 8.11. The simulation services misses in one cycle, so these use the measured miss rates with an assumed penalty.

| Data | Direct-mapped | 2-way | No cache |
|---|---:|---:|---:|
| Gaussian | 8.38 cycles | 4.27 cycles | 100 cycles |
| Noisy | 11.34 cycles | 4.93 cycles | 100 cycles |
| Triangle | 8.85 cycles | 4.45 cycles | 100 cycles |

Counting each dirty write-back as another 100-cycle memory access, the 2-way AMAT is 5.4–6.8 cycles and the direct-mapped AMAT is 11.8–16.4 cycles.

---

## Design decisions and limitations

- **Same capacity for both caches** (256 B), so the comparison isolates associativity,   as in the textbook's Examples 8.7 and 8.8.
- **16-byte blocks** to exploit the sequential data accesses in the PDF program.
- **Write-back + write-allocate**: repeated updates to the bins stay in the cache instead of going to memory every time (textbook Example 8.12: four stores to one block cost one write-back).
- **Byte and half-word access** — the textbook's caches are word-only; these caches also handle `lb`/`lh`/`lbu`/`lhu`/`sb`/`sh` using the byte offset and `funct3`.
- **No miss penalty is modelled**: misses complete in one cycle, so total cycle counts are unchanged. Modelling a slow main memory would need CPU stall logic.
- **Simulation-only parts**: the `initial` block that clears valid/dirty bits and the hit/miss counters (`final` + `$display`).

---

## How to run

Cache statistics come from the `cache` branch and are not produced on `main`.

Unit tests:

```bash
cd unit_tb && ./doit.sh tests/main_memory_tb.cpp tests/dm_cache_wrap_tb.cpp tests/sa2_cache_wrap_tb.cpp
```

Whole CPU, with cache statistics:

```bash
cd integration_tb && ./doit.sh 2>&1 | grep -E "RUN|CACHE:|PASSED"
```

To measure the direct-mapped cache, change `top.sv` to `dm_cache` with
`SET_BITS = 4` and run again (then switch back to `sa2_cache` with `SET_BITS = 3`).

## Appendix

Official test output with the hit/miss counters, for each cache (`TestPdf` line).

### Gaussian
| 2-way | Direct-mapped |
|:---:|:---:|
| ![Gaussian: 2-way cache hit rate](../media/cache_results/gaussian_2way.png) | ![Gaussian: Direct-mapped cache hit rate](../media/cache_results/gaussian_dm.png)
| 96.73% hit rate | 92.62% hit rate |

### Noisy sine
| 2-way | Direct-mapped |
|:---:|:---:|
| ![Noisy: 2-way cache hit rate](../media/cache_results/noisy_2way.png) | ![Noisy: Direct-mapped cache hit rate](../media/cache_results/noisy_dm.png) |
| 96.07% hit rate | 89.66% hit rate |

### Triangle
| 2-way | Direct-mapped |
|:---:|:---:|
| ![Triangle: 2-way cache hit rate](../media/cache_results/triangle_2way.png) | ![Triangle: Direct-mapped cache hit rate](../media/cache_results/triangle_dm.png) | 
| 96.55% hit rate | 92.15% hit rate |