# Personal Contribution Statement - Ivan Kwan

This document details my personal contributions to the RISC-V CPU design project. 

For this project, I took on the role of memory system and FPGA lead: I designed the data memory, cache hierarchy and main memory, and also ported the CPU onto the DE10-Lite. My work covers the following sections: 

1. **Single-Cycle CPU - Data memory unit + CPU test program `6_alu_ops`**
2. **Memory hierarchy - Main memory, direct-mapped cache, 2-way set-associative cache**
3. **FPGA porting**
4. **Reflection**
5. **AI Declaration**

---
## 1. Single-Cycle CPU

### 1.1 Data memory

During this phase of the project, I designed the [data memory unit](../rtl/data_memory.sv), along with its [unit testbench](../unit_tb/tests/data_memory_tb.cpp). 

The memory is 128 KB (`MEM_BYTES = 131072`), stored as one byte per entry. This matches the [data region of the memory map](../integration_tb/reference/images/memory_map.jpg). Since 2¹⁷ = 131072, only the bottom 17 bits of the ALU result are used as the byte address. The PDF dataset is loaded at `0x10000` with `$readmemh`, where `5_pdf.s` expects it. 

RISC-V is defined as little-endian. This means that the least significant byte is stored at the lowest address. For example, `sw` of `0x12345678` stores `0x78` at the smallest address.

`funct3` and `WriteEnable` (`WE`) dictate which operation is selected. `funct3` selects the size and sign (`lb`, `lh`, `lw`, `lbu`, `lhu`, `sb`, `sh`, `sw`), `WE` selects load or store.

The data memory has a single read/write port. The read is asynchronous and `ReadData` always shows the addressed data, via `always_comb`.

```verilog
always_comb 
    case (funct3)
        3'b000: ReadData = {{24{rd_byte[7]}},  rd_byte};    //lb
        3'b001: ReadData = {{16{rd_half[15]}}, rd_half};    //lh
        3'b010: ReadData = rd_word;                         //lw
        3'b100: ReadData = {24'b0, rd_byte};                //lbu
        3'b101: ReadData = {16'b0, rd_half};                //lhu
        default: ReadData = rd_word;
    endcase
```

**Sign vs zero extension**: `lb` / `lh` copy the top bit (`{24{rd_byte[7]}}`), while `lbu` / `lhu` fill with zeroes. 

The write is synchronous. It happens on the rising clock edge, when `WE` is high. Storing one byte per entry makes `sb` / `sh` simple.

**Testing**: The [unit testbench](../unit_tb/tests/data_memory_tb.cpp) consists of 12 tests, all designed to ensure the data memory works as intended. For example, `SbWritesOneByteOnly` catches a store that overwrites neighbouring bytes and `LoadOnlyFunct3DoesNotWrite` checks that a write with a load-only `funct3` (`100`) is ignored. 

In the `cache` branch, this module was replaced first by the [direct-mapped cache](../rtl/dm_cache.sv) and subsequently by the [2-way set-associative cache](../rtl/sa2_cache.sv), which the final CPU uses.

### 1.2 CPU test program `6_alu_ops`

I also wrote the CPU test [`6_alu_ops`](../integration_tb/asm/6_alu_ops.s), which tests the ALU instructions that tests 1-5 do not cover. It covers the following instructions:

| Instruction | Immediate variant |
| --- | --- |
| `sub` | — |
| `and` | `andi` |
| `or` | `ori` |
| `xor` | `xori` |
| `sll` | `slli` |
| `srl` | `srli` |
| `sra` | `srai` |
| `slt` | `slti` |
| `sltu` | `sltiu` |

RISC-V does not contain `subi`, because subtraction can be done with `addi` and a negative immediate. 

I used the checksum idea, where every result is added to `s0`. One wrong result changes the final `a0`, making it different from the expected `a0 = 205`. The operands include a negative value (`-8`), so that `sra` and `srl`, and `slt` and `sltu` give different results. Otherwise, a bug that swapped them would not change the checksum. 


## 2. Memory hierarchy (main memory and the caches)

For this phase of the project, I focused on main memory and caches. 

In modern processors, main memory (DRAM) is slow and a small fast cache in front of it cuts the average access time. Following this, I built a block-based main memory unit, followed by a direct-mapped cache, and finished with a 2-way set-associative cache. I compared both caches on the PDF programs to determine their effectiveness. 

For full details, see [README Section 5](../README.md#5-data-cache).

### 2.1 Main memory

I built [`main_memory.sv`](../rtl/main_memory.sv), a 128 KB block-based memory which moves whole 16-byte blocks instead of single bytes. Storage is still one byte per entry, but each port transfers one full cache line.

```verilog
// read: async, assemble a 16-byte block for a cache fill
always_comb begin
    for (int k = 0; k < BLOCK_BYTES; k++)
        rdata[8*k +: 8] = mem[raddr + ADDR_WIDTH'(k)];
end

// write: on clk edge, write back a whole dirty block
always_ff @(posedge clk)
    if (we)
        for (int k = 0; k < BLOCK_BYTES; k++)
            mem[waddr + ADDR_WIDTH'(k)] <= wdata[8*k +: 8];
```

`rdata[8*k +: 8]` means "8 bits starting at `8k`", so byte `k` of the block goes into bits `8k` to `8k + 7`. Byte 0 is at the bottom, maintaining the same little-endian order as the rest of the CPU. The read is still asynchronous (a cache fill completes in the same cycle) and the write is still clocked (a write-back happens on the edge). Thus, this costs no extra cycles in simulation. 

**Testing**: [`main_memory_tb.cpp`](../unit_tb/tests/main_memory_tb.cpp) consists of 7 tests, designed to ensure the main memory works as intended. For example, `ReadAndWriteSameCycle` checks that a cache fill (read) and a write-back (write) to different blocks can happen in the same cycle, as on a miss that evicts a dirty line.

### 2.2 Direct-mapped cache

The [direct-mapped cache](../rtl/dm_cache.sv) was the first cache I built, as it was simpler than the 2-way set-associative cache. It consists of 16 sets x 16-byte blocks and uses write-back, write-allocate. I used the same ports for both caches so that it would be easy to replace them and compare their effectiveness. 

Each address is split as follows:

| tag [16:8] | set [7:4] | offset [3:0] |
| --- | --- | --- |
| 9 bits | 4 bits | 4 bits |

The offset picks the byte in the 16-byte block, the set picks one of 16 lines, and the tag identifies which block is stored there. The sizes come from parameters (`OFFSET_BITS`, `SET_BITS`), so the code works for other sizes. 

**How an access works**
1. The cache checks if there is a hit:
```verilog
    assign hit = tag == tags[set] && valid[set];
```
2. The block is selected. 
3. For loads, `funct3` selects the size, which is sign- or zero-extended. See [1.1](#11-data-memory).
4. For stores, the new bytes are merged into a copy of the block (`new_block`), which is written into the cache. The dirty bit is set to `1`.
5. On a miss, if the old line is valid and dirty, it is sent to main memory at its old address, which is rebuilt from the old tag.
```verilog
    assign mem_waddr    = {tags[set], set, {OFFSET_BITS{1'b0}}};    
```

- **Write-back**: instead of write-through, I used write-back because it uses fewer memory writes. Stores only update the cache, and memory is written once when a dirty line is evicted. The tradeoff is that it requires a dirty bit and write-back logic. A dirty line is one that has been written to since it was loaded, so memory holds an old copy.
- **Write-allocate**: On a store miss, the block is fetched first, so later loads to it hit. 
- **`MemRead`**: only real loads and stores touch the cache. Without it, every instruction's ALU result would look like a memory access and result in fills. 

On a store miss, both `if`s run in the same `always_ff`. The later `<=` wins, so the fill and store happen in one cycle. 

**Testing**: [`dm_cache_wrap.sv`](../rtl/dm_cache_wrap.sv) connects the cache to `main_memory`, so the tests check the real interaction between the two. The 13 tests cover hits and misses, load sizes, store merging and write-back, and three reproduce textbook examples (8.7, 8.9, 8.12). I checked the cache against known answers from the textbook and verified that it works as intended. 

`Example8_7_ConflictMisses` highlights the weakness of the direct-mapped cache: two addresses that map to the same set keep evicting each other. This is resolved with the [2-way set-associative cache](#23-2-way-set-associative-cache).

### 2.3 2-way set-associative cache

The [2-way set-associative cache](../rtl/sa2_cache.sv) consists of 8 sets x 2 ways x 16-byte blocks. It still contains 256 bytes and also uses write-back and write-allocate, but with LRU replacement. 

The introduction of 2 ways resolves the conflict mentioned in [2.2](#22-direct-mapped-cache). Two blocks that map to the same set can now both be stored. I designed both caches to have the same total size, so that any comparison between them measures the effect of associativity.

**Changes**

| | Direct-mapped | 2-way |
| --- | --- | --- |
| Sets x ways | 16 x 1 | 8 x 2 |
| Address split | `tag[16:8]`, `set[7:4]` | `tag[16:7]`, `set[6:4]` (1 fewer set bit -> 1 more tag bit) |
| Storage | `data[set]` | `data[set][way]`, plus one `lru` bit per set |
| Replacement | no choice (one line per set) | empty way first, otherwise least recently used (LRU) |

The load / store logic, `new_block` merge and write-back are unchanged. They now index `[set][way]` instead of `[set]`. Building the direct-mapped cache first made this a small, safe step.

**Way selection**

```verilog
assign hit0 = tag == tags[set][0] && valid[set][0];
assign hit1 = tag == tags[set][1] && valid[set][1];
assign victim = !valid[set][0] ? 0 : !valid[set][1] ? 1 : lru[set];
assign way = hit ? hit1 : victim;
```

Both ways are compared in parallel. On a hit, `way` is the way that hit. `hit1` is already the way number: 1 if way 1 hit, otherwise 0. On a miss, `victim` picks an empty way first. If none are empty, it evicts the LRU way.

**LRU**

```verilog
lru[set] <= (!way); // the other way is now the least recently used
```
With 2 ways, the LRU is simply the way that was not just used. Hence, 1 bit is enough. The LRU is updated on every access, for both hits and misses. This is checked explicitly in the test `LruUpdatedOnHit`. 

**Write-back**

This is the same as the direct-mapped cache, but it uses the victim way's tag and dirty bit. See [README Section 5.3.6](../README.md#536-write-back) for more.

**Testing**

Most of the tests for the direct-mapped cache were applicable to the 2-way set-associative cache, except for `Example8_7_ConflictMisses`. This was replaced with `Example8_8_NoConflictWithTwoWays`. For the same kind of pattern (two addresses that map to the same set, alternating) the direct-mapped cache gave 10/10 misses. It now gives only 2 misses and 8 hits. This shows that the 2-way cache resolves the problem. 

I also created 3 new tests for the 2-way cache. 

| Test | Purpose |
| --- | --- |
| `FillsEmptyWayFirst` | A miss uses an empty way before evicting anything |
| `Example8_10_LruEvictsOldest` | Textbook Example 8.10, the LRU way is evicted |
| `LruUpdatedOnHit` | A hit makes that way the most recently used |

After testing to ensure that the 2-way set-associative cache worked as intended, I replaced `dm_cache` with `sa2_cache` in the single-cycle `top.sv`. Since both caches have the same ports, I only needed to change two lines. 

All 14 CPU tests pass with either cache. To measure the improvement, I added hit/miss counters to track the hit rate. For more, see [README Section 5.4](../README.md#54-key-results).

### 2.4 Measuring the improvement

The counters count every load / store, the hits and the write-backs, and print a summary when the simulation ends. These counters are only on the cache branch, in simulation. I ran [`5_pdf.s`](../integration_tb/asm/5_pdf.s) with all three datasets because one dataset is not enough to compare caches. 

| Data | Hit rate: direct-mapped | Hit rate: 2-way | AMAT: direct-mapped | AMAT: 2-way |
|---|:---:|:---:|:---:|:---:|
| Gaussian | 92.62% | 96.73% | 8.38 cycles | 4.27 cycles |
| Noisy | 89.66% | 96.07% | 11.34 cycles | 4.93 cycles |
| Triangle | 92.15% | 96.55% | 8.85 cycles | 4.45 cycles |

The 2-way cache reduces misses by 56-62% and write-backs by 63-65%, and roughly halves AMAT. See [README Section 5.4](../README.md#54-key-results) and [cache_README](../docs/cache_README.md) for the full count and screenshots.

**Average Memory Access Time (AMAT)**

The formula for AMAT is: AMAT = hit time + miss rate x miss penalty (Harris & Harris, Eq. 8.2).

Taking Gaussian direct-mapped cache for example, 1 + 0.0738 x 100 = 8.38 cycles. 

This is an estimation; the simulation serves misses in one cycle, so I combined the measured miss rates with an assumed 1-cycle hit and 100-cycle miss (from Example 8.11).

**Why the 2-way helps**

The direct-mapped cache struggles because the 256 one-byte bins alone fill the entire 256-byte cache. Every new data block must evict something. In the direct-mapped cache, there's only one way, so it frequently evicts a busy, dirty bin block, which has to be written back and fetched again. 

The 2-way cache fixes this with its 2 ways and LRU. The new data block usually evicts a rarely used bin block, so the busy bins stay in the cache. Write-backs fall even more than misses because an evicted idle bin is written back once, while in the direct-mapped cache an active bin can be evicted and written back repeatedly. 

**Lower bound**

Every data block and each of the 16 bin blocks must miss once, so the Gaussian program has at least 977 compulsory misses. The 2-way cache ([1,524 misses](../media/cache_results/gaussian_2way.png)) is much closer to that limit than the direct-mapped cache ([3,439 misses](../media/cache_results/gaussian_dm.png)).

`a0` is the same with both caches (15363, 25513 and 39404), so the cache changes performance, not results. 

### 2.5 Reflection

Before I wrote any code for the direct-mapped cache, I had set aside time to determine my design choices for the two caches. Deciding that both caches would have the same ports allowed me to transition from the direct-mapped cache to the 2-way set-associative cache smoothly. I also designed both caches to finish misses in the same cycle, allowing Gregory to merge the cache into the pipelined CPU without changing the hazard unit. This reinforced the importance of forward planning. 

I also deliberately broke the caches to check that the tests caught each bug, for example, writing back to the new tag's address instead of the old one, or a reversed LRU update; each was caught by at least one test. This drove home the fact that a passing test suite isn't enough; it also has to fail when the design is incorrect. 

In the current design, a miss costs 0 extra cycles, so in simulation the cache does not change the cycle count at all. The CPU would run exactly as fast with `data_memory`. The only evidence that the cache helps comes from the hit/miss counts and the AMAT estimate in [2.4](#24-measuring-the-improvement), where I assumed a 100-cycle penalty. With more time, I would model a slow main memory and stall the pipeline on a miss, so the 2-way cache's lower miss rate would show up as a real reduction in cycles per instruction (CPI). Furthermore, the asynchronous byte-wide main memory had to be rewritten for the FPGA's block RAM. Given another chance, I would have tried to design the memory for hardware from the start. 

## 3. FPGA

After we had finished the pipelined CPU, we wanted to show that it works on hardware and not just Verilator, so we decided to port it onto a DE10-Lite. I edited the RTL files and the Quartus build; Gregory helped with the setup, testing, register-file reset and `PROG_FILE` (see [Gregory's statement, FPGA Porting](Gregory.md#4-fpga-porting)). Our friends from EEE also helped us with Quartus installation and the pin assignments. 

For full details, see [README Section 7](../README.md#7-fpga-de10-lite).

### 3.1 Getting the design to fit: block RAM

The first problem I encountered was the M9K block RAM. It only supports synchronous reads, so our asynchronous memories could not use it and would have to be built from flip-flops instead. 128 KB is 1,048,576 bits, so as flip-flops it would require about 1 million registers, far more than the 49,760 on the MAX 10. I briefly considered a synchronous read on the rising edge, but quickly realised this would add a cycle of latency, meaning I would need stalls or an extra pipeline stage. Ultimately, I designed it such that it reads on the falling edge. This means that the data is ready by the next rising edge, so the pipeline still sees it in the same cycle. 

The drawback to this decision is that the read and the subsequent logic have to fit in half a cycle. This is fine at 3 kHz, but it would limit Fmax.

**`main_memory`**

I also edited `main_memory` to become an array of 128-bit blocks, and `instruction_memory` became a falling-edge ROM. With one 128-bit entry per block, a whole cache line is a single RAM word. This lets Quartus map it as a simple dual-port RAM: one port reads the fill while the other writes the write-back, in the same cycle, just as the cache requires. The byte-wide version would need 16 separate reads per fill, which block RAM cannot accomplish in one cycle.

**Loading the data**

Quartus unrolls `initial` loops during compilation. The byte-by-byte packing loop (131,072 iterations) hit its loop limit. For synthesis, `main_memory` loads a pre-packed `data_blocks.hex` (one 128-bit block per line) directly, while Verilator keeps the byte loader, selected with `` `ifdef VERILATOR ``. See [README Section 7.4](../README.md#74-memories---block-ram) for the format. 

**Testbenches**

I updated the `main_memory`, `dm_cache_wrap` and `sa2_cache_wrap` testbenches to accommodate the falling-edge timing. They still pass (7/7, 13/13 and 16/16). The bug this exposed is described in 3.2.

**Evidence**

![Quartus Fitter RAM Summary](<media/fitter_ram_summary.png>)

Quartus's Fitter RAM Summary confirms that both memories were implemented as M9K block RAM: `main_memory` as an 8192 x 128 simple dual-port RAM (128 M9Ks) and `instruction_memory` as a 1024 x 32 ROM (1024 32-bit instructions, 4 M9Ks). In total, the design uses 132 of the 182 M9Ks and 1,081,344 memory bits, exactly 128 KB + 4 KB, while only 17% of the logic elements are used. 

Had I designed the memories to be synchronous from the start, as noted in [2.5](#25-reflection), this rewrite would not have been required.

### 3.2 Debugging

**Testbench race after the falling-edge change** 

After `main_memory` moved to the falling edge, the `dm_cache_wrap` / `sa2_cache_wrap` tests failed even though the RTL was correct. The fills returned stale data.

This is because the old `access()` helper changed the inputs (`addr`, `MemRead`, ...) and set `clk = 0` before a single `eval()`. This meant that the falling edge arrived in the same evaluation as the new address. `main_memory` therefore latched `raddr` before the cache had worked out which block it needed: it read the previous access's address. With the old asynchronous memory this did not matter, because the read simply followed `raddr`.

To resolve this, I rewrote the helper to:
1. raise `clk` and call `eval()` with the inputs idle,
2. apply the inputs and call `eval()` again so the cache's combinational outputs settle,
3. only then drive the falling edge.

I also rewrote `WriteOnlyOnClockEdge` as `WriteOnlyOnFallingEdge`, since a rising edge alone must no longer write. `readBlock` now needs a clock edge because `rdata` is registered.

This taught me that a testbench encodes a timing model. When the hardware's timing changes, the testbench must change with it. 

**SystemVerilog that Verilator accepted but Quartus rejected**

1. **`localparam` in a parameter list**: `BLOCK_BITS` in `dm_cache` / `sa2_cache` was changed to `parameter`.
2. **Loop limit**: the 131,072-iteration loop that loads data byte-by-byte went over Quartus's constant loop limit. I first raised the `VERILOG_CONSTANT_LOOP_LIMIT` in the `.qsf`, before switching to loading the pre-packed `data_blocks.hex`. See [3.1](#31-getting-the-design-to-fit-block-ram) for more.
3. **Parameter string**: not supported by Quartus Lite, so `PROG_FILE` became untyped.

I realised that just because a design passes on Verilator does not mean the design will synthesise. The best practice is to compile in both tools early and weed out any errors. 

**Power-on reset**

I realised that immediately after programming, the board showed a garbage count until I pressed KEY0. Flip-flops power up as 0, so the CPU started at `0x00000000`, instead of the reset address `0xBFC00000`, outside the program. To resolve this, I designed a 4-bit `pwr_rst_cnt` that holds `rst` high for 15 CPU clocks after programming, OR'd with `~KEY[0]`. This mirrors the testbench, which holds reset for 10 cycles. Gregory also added a synchronous reset to the register file, so `rst` clears x1-x31.

### 3.3 Design decisions

**Wrap the CPU, don't edit it**

The board wrapper `fpga_top` instantiates `top` unchanged and only overrides parameters (`BTB_BITS`, `PROG_FILE`). Everything specific to the board stays in the wrapper: the clock divider, reset, display and LEDs. I chose this because simulation and hardware run the same RTL, so the Verilator tests remain valid for what's on the board. However, the memories still had to change ([3.1](#31-getting-the-design-to-fit-block-ram)), so this was not fully achievable.

**16-entry BTB on the board**

`top #(.BTB_BITS(4))` means that there are 16 entries on the FPGA, against 256 in simulation. The BTB is built from flip-flops, not block RAM. Each entry holds a valid bit, a 32-bit PC, a 32-bit target and 2 state bits, so about 67 bits. 256 entries is about 17k registers; 16 entries is about 1k. Since the test programs have only a few branches, 16 entries should be enough. In a larger program, more branches would share an entry and evict each other, causing more mispredictions.

**The CPU clock: a divider bit, `DIV_BITS = 14`**

Initially, I set `DIV_BITS = 16` (≈ 763 Hz). After several changes, I set `DIV_BITS = 14` (≈ 3.05 kHz), because it is fast enough that the programs finish in a reasonable time but still slow enough that the half-cycle memory read (see [3.1](#31-getting-the-design-to-fit-block-ram)) has plenty of margin. For the F1 program, this also allowed us to observe the random delay.

However, the CPU clock is a counter bit, not a PLL output or a clock enable. It is a derived clock that `clk.sdc` does not constrain, so Quartus's timing analysis does not cover the CPU (the 285.71 MHz Fmax is only for the divider). Given more time, I would have run the CPU on the 50 MHz clock with a clock enable.

### 3.4 Results

The F1 program and all three PDF datasets ran on the DE10-Lite and gave the same `a0` as simulation (15363, 25513, 39404). This shows that the falling-edge memories and the wrapper preserved the CPU's behaviour. Videos of the F1 program and the PDF program with all three datasets can be found in [README Section 7.7](../README.md#77-results).

## 4. Reflection

I found the porting of the CPU design onto the FPGA to be the most challenging part of this project. I was unfamiliar with the FPGA and had little knowledge on how to set it up, let alone configure our design to fit the board. It was thus all the more fulfilling when I successfully ported the design and confirmed that it works in both simulation and hardware. 

With the conclusion of this project, these are my takeaways:

1. Clear goal setting is key to working efficiently: initially, we had not planned to port the design onto an FPGA. As a result, I had to rewrite the memories to fit the hardware limitations. 
2. Improved knowledge of software and hardware design: first-hand experience working on the memory components allowed me to gain a deeper and much more comprehensive understanding of the CPU, for example, that a cache can look useless in simulation without a miss penalty, so its benefit must be measured with AMAT, and that Verilator passing does not mean the design synthesises.
3. Improved knowledge of Git: prior to this project, I had little experience with Git. Using Git as a repository and a tool for collaboration allowed me to gain a deeper understanding of Git, especially the importance of branches. There were some occasions where we had to undo merges, notably when I accidentally merged the `fpga` branch into the `main` branch, which replaced the simulation memories with the FPGA versions. Gregory and I reverted the merge and because the FPGA work was done on its own branch, nothing was lost. I later learnt that a revert stays in history, so bringing `main`'s changes back into `fpga` needed extra care.
4. Collaboration and time management: with the four of us working on different yet interconnected aspects of the project, I was reminded of the importance of effective communication and time management. Agreeing on the interfaces and module names at the start of the project allowed us to merge our parts into the final CPU smoothly, especially when Gregory integrated the cache into the final CPU. 

Seeing 15363 appear on the DE10-Lite's display, the same value as in simulation, was the moment the whole memory system, from data memory to cache to block RAM, came together. 

## 5. AI Declaration

The team's AI declaration can be found at [README Section 10](../README.md#10-ai-usage-declaration). 

On a personal level, I used AI (Claude) for research and debugging. I explicitly prompted AI to give me hints and clues, so that I could learn by implementing the code myself. I wrote the RTL for my components myself. My usage of AI in this project is as follows:

- conducting research regarding the implementation of the caches
- conducting research regarding porting the CPU over to the DE10-Lite (M9K block RAM, Quartus limitations)
- conducting research into the writing of the `awk` command to generate `data_blocks.hex` from `data.hex`
- debugging errors that Verilator did not flag
- creation of unit testbenches for edge cases that I did not think of
- recovery following an accidental Git merge