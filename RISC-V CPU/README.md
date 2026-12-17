# RISC-V CPU: pipelined RV32I processor with cache and branch prediction, on FPGA

A RISC-V (RV32I) processor in SystemVerilog, built up from a single-cycle CPU to a **5-stage pipelined CPU** with full hazard handling. It was extended with a **2-way set-associative write-back data cache** and **2-bit dynamic branch prediction**. Every module has a self-checking unit testbench (C++ / GoogleTest on Verilator), and the final design runs on a **DE10-Lite FPGA**.

| | |
|---|---|
| ![Pipelined CPU running the PDF program on the DE10-Lite](media/fpga/pdf_gaussian_board.jpg) | **Results at a glance**<br>• All 14 CPU test programs pass, plus F1 and PDF on Vbuddy<br>• Branch prediction: up to **1.66× speedup**, CPI 1.667 → 1.007 on loops<br>• 2-way cache: **96–97% hit rate**, about half the AMAT of direct-mapped<br>• FPGA: 17% of logic elements, both memories in block RAM, results match simulation |

> Built by a team of four (Gregory Tan, Ivan Kwan, Hanns, Sijie) as a second-year Electronic & Information Engineering project. **My part:** the memory hierarchy (data memory, block-based main memory, the direct-mapped and 2-way set-associative caches and their testbenches), integrating the cache into the pipeline, and porting the CPU to the FPGA. The full split is in [Team Contributions](#9-team-contributions), and my write-up is in [individual statements/Ivan.md](individual%20statements/Ivan.md).

## Highlights

- **Full RV32I** instruction set, including byte/half-word loads and stores, `auipc`, `jal` and `jalr`.
- **5-stage pipeline** (Fetch, Decode, Execute, Memory, Writeback) with forwarding from Memory and Writeback, load-use stalls and branch flushes.
- **Data cache:** 256 B, 2-way set-associative with LRU replacement, write-back and write-allocate, byte/half/word access. Compared against a direct-mapped version.
- **Branch prediction:** a 256-entry branch target buffer with 2-bit saturating counters. A correctly predicted taken branch costs no extra cycles.
- **FPGA port (DE10-Lite, Quartus):** memories moved to synchronous M9K block RAM, a power-on reset, a clock divider, and `a0` shown in decimal on the 7-segment displays.
- **Verification:** unit testbenches for each module, 12 test programs including dedicated hazard tests, and fault injection to show the cache tests catch real bugs.

## Table of Contents

- [1. Overview](#1-overview)
- [2. Repo Layout and Branches](#2-repo-layout-and-branches)
- [3. Single-cycle CPU](#3-single-cycle-cpu)
- [4. Pipelined CPU](#4-pipelined-cpu)
- [5. Data Cache](#5-data-cache)
- [6. Branch Prediction](#6-branch-prediction)
- [7. FPGA (DE10-Lite)](#7-fpga-de10-lite)
- [8. Verification and Results](#8-verification-and-results)
- [9. Team Contributions](#9-team-contributions)
- [10. AI Usage Declaration](#10-ai-usage-declaration)

## 1. Overview

We first built a single-cycle RV32I CPU, then turned it into a 5-stage pipelined CPU with full hazard handling. We extended the pipeline with a 2-way set-associative data cache and 2-bit dynamic branch prediction. The final CPU passes all 14 tests and runs the F1 lights and PDF (probability distribution) programs on the Vbuddy display board. It was also ported to a DE10-Lite FPGA.

**Tools:** SystemVerilog, Verilator, C++ / GoogleTest, RISC-V GNU toolchain, Intel Quartus Prime Lite 20.1.

**Quick start** (Linux or WSL with Verilator and the RISC-V toolchain):
```bash
(cd integration_tb && ./doit.sh)              # run every CPU test program
(cd unit_tb && ./doit.sh tests/*_tb.cpp)      # run the unit testbenches
```

## 2. Repo layout and branches

**Repo layout**
- `rtl/` - processor source; [`rtl/README.md`](rtl/README.md) lists who wrote each file
- `integration_tb/` - whole-CPU tests: test programs (`asm/`), F1 program (`f1/f1.s`), run scripts (`doit.sh`, `f1.sh`, `pdf.sh`) and evidence (`evidence/`: test results, F1 videos, PDF photos)
- `unit_tb/` - unit testbenches for individual modules
- `fpga/` - DE10-Lite port: Quartus project, board wrapper and FPGA versions of the memory modules
- `docs/` - detailed cache results
- `media/` - diagrams, FPGA photos and videos
- `individual statements/` - my personal statement ([Ivan.md](individual%20statements/Ivan.md))

**Branches**

The project was developed in stages, each on its own branch. This archive holds the final `main` branch:
- `main` - Full RV32I instruction set on a 5-stage pipelined CPU with full hazard handling, 2-way set associative cache and 2-bit dynamic branch prediction
- `pipeline` - 5-stage pipelined CPU with full hazard detection and handling for data and control hazards
- `cache` - Direct-mapped and 2-way set-associative caches on the single-cycle CPU. The 2-way cache is also implemented on the pipelined CPU on `main`. 
- `branch_predictor` - 2-bit dynamic branch prediction implementation on pipelined CPU
- `single-cycle` - Single cycle CPU with full RV32I instruction set
- `fpga` - Full CPU design from main branch modified to fit onto a DE10-Lite FPGA. Its FPGA files are included in this archive under `fpga/`

## 3. Single-cycle CPU
### 3.1 Overview

Our single-cycle CPU was built from the basic CPU of an earlier course lab, using the following schematic:
<img src="media/single_cycle_microarchitecture.png"/>


### 3.2 Control Unit

The control unit (`rtl/control_unit.sv`) decodes `opcode`, `funct3` and `instr[30]` into every control signal needed for RV32I. It has two parts: a main decoder and an ALU decoder.

Every output is set to 0 before the `case` statement. An unknown opcode therefore writes nothing and does not jump, and an all-zeros instruction (used later as a pipeline bubble) does nothing.

| Instruction | `RegWrite` | `ResultSrc` | `MemWrite` | `ALUSrcA` | `ALUSrcB` | `ImmSrc` | `Branch` | `Jump` | `Jalr` | `ALUOp` |
|---|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| R-type | 1 | 00 | 0 | 0 | 0 | – | 0 | 0 | 0 | 10 |
| I-type ALU | 1 | 00 | 0 | 0 | 1 | 000 | 0 | 0 | 0 | 10 |
| Load | 1 | 01 | 0 | 0 | 1 | 000 | 0 | 0 | 0 | 00 |
| Store | 0 | 00 | 1 | 0 | 1 | 001 | 0 | 0 | 0 | 00 |
| Branch | 0 | 00 | 0 | 0 | 0 | 010 | 1 | 0 | 0 | 01 |
| `jal` | 1 | 10 | 0 | 0 | 0 | 100 | 0 | 1 | 0 | 00 |
| `jalr` | 1 | 10 | 0 | 0 | 1 | 000 | 0 | 1 | 1 | 00 |
| `lui` | 1 | 00 | 0 | 0 | 1 | 011 | 0 | 0 | 0 | 11 |
| `auipc` | 1 | 00 | 0 | 1 | 1 | 011 | 0 | 0 | 0 | 00 |

`ResultSrc`: `00` = ALU result, `01` = data memory, `10` = PC + 4 (return address for `jal`/`jalr`).
`ALUSrcA`: `0` = rs1, `1` = PC (for `auipc`). `ALUSrcB`: `0` = rs2, `1` = immediate.

The ALU decoder turns `ALUOp` into the 4-bit `ALUControl`:

| `ALUOp` | Used by | `ALUControl` |
|---|---|---|
| `00` | loads, stores, `jalr`, `auipc` | `0000` (add) |
| `01` | branches | `1000` (subtract, to set the ALU flags) |
| `10` | R-type, I-type ALU | `{bit3, funct3}` |
| `11` | `lui` | `1111` (pass B) |

```verilog
assign bit3 = funct7_5 && (opcode == 7'b0110011 || funct3 == 3'b101);
```

`bit3` uses `instr[30]` only for R-type instructions (to tell `sub` from `add`, and `sra` from `srl`) and for shifts with `funct3 = 101` (to tell `srai` from `srli`). For other I-type instructions, `instr[30]` is part of the immediate, so an `addi` with a negative immediate must not be decoded as a subtract.

### 3.3 Immediate Extend

The extend unit (`rtl/sign_extend.sv`) builds the 32-bit immediate for each instruction format, selected by `ImmSrc`:

| `ImmSrc` | Format | Bits used | Result |
|---|---|---|---|
| `000` | I | `instr[31:20]` | sign-extended 12-bit |
| `001` | S | `instr[31:25]`, `instr[11:7]` | sign-extended 12-bit |
| `010` | B | `instr[31]`, `instr[7]`, `instr[30:25]`, `instr[11:8]`, `0` | sign-extended 13-bit |
| `011` | U | `instr[31:12]` | upper 20 bits, lower 12 bits zero |
| `100` | J | `instr[31]`, `instr[19:12]`, `instr[20]`, `instr[30:21]`, `0` | sign-extended 21-bit |

Lab 4 only needed I-type and B-type. U-type (`lui`, `auipc`) and J-type (`jal`) were added for the full RV32I instruction set.

### 3.4 Branch Decision Unit

In Lab 4 the control unit decided whether to branch, which only worked for `beq`. For RV32I this decision was moved into a separate branch unit (`rtl/branch_unit.sv`). The control unit now only says what kind of instruction it is (`Branch`, `Jump`, `Jalr`), and the branch unit combines this with `funct3` and three ALU flags: `Zero`, `LT` (signed less-than) and `LTU` (unsigned less-than).

| `funct3` | Instruction | Taken when |
|---|---|---|
| `000` | `beq` | `Zero` |
| `001` | `bne` | `~Zero` |
| `100` | `blt` | `LT` |
| `101` | `bge` | `~LT` |
| `110` | `bltu` | `LTU` |
| `111` | `bgeu` | `~LTU` |

The output `PCSrc[1:0]` selects the next PC:

| `PCSrc` | Next PC | When |
|---|---|---|
| `00` | PC + 4 | no branch, or branch not taken |
| `01` | PC + imm | taken branch, `jal` |
| `10` | (rs1 + imm) & ~1 | `jalr` |

`Jalr` is checked before `Jump`, because the control unit sets both signals for `jalr`.

### 3.5 Testing

Each module has a self-checking unit testbench in `unit_tb/tests/`, written in C++ with GoogleTest on Verilator.

| Testbench | Tests | What is checked |
|---|:---:|---|
| `control_unit_tb.cpp` | 1 (14 cases) | One table row per instruction with all 10 expected outputs. Includes `addi` with `instr[30] = 1` (must not become `sub`), `sra`/`srai`, and an unknown opcode (must not write or jump) |
| `sign_extend_tb.cpp` | 6 | I, S, B, U and J immediates, including negative values; an invalid `ImmSrc` gives 0 |
| `branch_unit_tb.cpp` | 8 | All six branch conditions, using `0xFFFFFFFF` and `1`, where signed and unsigned comparisons disagree; invalid `funct3`; non-branch instructions; `jal`; `jalr` gives `10`, not `01` |

To run them:
```shell
cd unit_tb
./doit.sh tests/control_unit_tb.cpp tests/sign_extend_tb.cpp tests/branch_unit_tb.cpp
```

## 4. Pipelined CPU

### 4.1 Overview
We extended the single-cycle design into a fully pipelined 5-stage design. Our design follows this schematic: 

<img src="media/pipelined_cpu.png"/>
Figure taken from Harris & Harris,
Digital Design and Computer Architecture: RISC-V Edition, © Morgan Kaufmann.

### 4.2 Pipeline Architecture

The pipeline is split into five stages. Each stage is its own module, and `rtl/top.sv` connects them through four pipeline registers. Signal names follow the Harris & Harris schematic, with a suffix for the stage they belong to (F, D, E, M, W).

| Stage | Module | What it does |
|---|---|---|
| Fetch | `fetch_stage.sv`, `instruction_memory.sv` | PC register (held when `StallF = 1`), PC + 4, and the next-PC mux |
| Decode | `decode_stage.sv` | Control unit, register file read, immediate extend. Also outputs `Rs1D`, `Rs2D` and `RdD` for the hazard unit |
| Execute | `execute_stage.sv` | `ALUSrcA`/`ALUSrcB` muxes, ALU, branch unit and the branch/jump target adder |
| Memory | `data_memory.sv` | Loads and stores; byte, half or word selected by `funct3M` |
| Writeback | `writeback_stage.sv` | Result mux: ALU result, memory data, or PC + 4 |

**Pipeline registers**

All four pipeline registers are instances of one module, `rtl/pipeline_reg.sv`, with a `WIDTH` parameter:

```verilog
always_ff @(posedge clk, posedge rst) begin
    if (rst)
        q <= '0;
    else if (clr)       // flush: insert a bubble
        q <= '0;
    else if (en)        // en = 0: stall, hold the old value
        q <= d;
end
```

A flush loads all zeros. Because every control signal from the control unit is 0 for an all-zeros instruction, the cleared register behaves as a bubble that writes nothing. If `clr` and `en` are both active, `clr` wins, so a flush always happens.

| Register | Width | Control signals | Data |
|---|:---:|---|---|
| F → D | 128 | – | `Instr`, `PC`, `PCPlus4`, `PredPCNext` |
| D → E | 223 | `RegWrite`, `ResultSrc`, `MemWrite`, `Jump`, `Branch`, `Jalr`, `ALUControl`, `ALUSrcA`, `ALUSrcB` | `RD1`, `RD2`, `PC`, `ImmExt`, `PCPlus4`, `PredPCNext`, `Rs1`, `Rs2`, `Rd`, `funct3` |
| E → M | 108 | `RegWrite`, `ResultSrc`, `MemWrite` | `ALUResult`, `WriteData`, `PCPlus4`, `Rd`, `funct3` |
| M → W | 104 | `RegWrite`, `ResultSrc` | `ALUResult`, `ReadData`, `PCPlus4`, `Rd` |

The F → D register uses `en = ~StallD` and `clr = FlushD`; the D → E register uses `clr = FlushE` (see [4.3](#43-hazard-handling)).

**Changes from the textbook design**

- **More branch types.** The textbook only supports `beq`, using `PCSrcE = BranchE & ZeroE | JumpE`. We reused the branch unit from [3.4](#34-branch-decision-unit) in Execute, so all six branches work. `PCSrcE` stays 2 bits. Fetch does not use it directly: the next PC is the branch predictor's guess, and Execute sends back `PCActualE` and `MispredictE` to correct it (see [6.5](#65-misprediction-handling)).
- **`jalr` support.** The target adder's base is chosen by `JalrE`:

  ```verilog
  assign TargetBaseE = JalrE ? SrcAE : PCE;
  assign PCTargetE   = (TargetBaseE + ImmExtE) & ~32'd1;
  ```

  `SrcAE` comes after the forwarding mux, so `ret` (`jalr x0, 0(ra)`) uses the most recent value of `ra`, even if it was written by the instruction just before.
- **`auipc` support.** An `ALUSrcA` mux in Execute selects rs1 or `PCE` as ALU input A.
- **Byte and half-word memory access.** `funct3` is carried down to the Memory stage, so the data memory knows the access size.
- **Register file timing.** The register file writes on the falling clock edge, so an instruction in Writeback can write a register in the first half of the cycle and an instruction in Decode can read the new value in the second half.

**Testing**

| Testbench | Tests | What is checked |
|---|:---:|---|
| `pipeline_reg_tb.cpp` | 4 | Load, stall (`en = 0` holds), flush (`clr = 1` clears), asynchronous reset |
| `fetch_stage_tb.cpp` | 5 | Reset to `0xBFC00000`, predicted not taken (PC + 4), predicted taken, mispredict redirect, stall |
| `decode_stage_tb.cpp` | 4 | Real instruction encodings (`add x3, x1, x2`; `addi x5, x1, -3`; `sw x2, 8(x1)`), register write through the Writeback port, `a0` output |
| `execute_stage_tb.cpp` | 4 | `add`; taken `beq` (target = PC + imm); `jal`; `jalr` (target = rs1 + imm) |
| `writeback_stage_tb.cpp` | 1 | Result mux selects |

All of the tests in 3.5 and in this table pass on both the `pipeline` branch and `main`.

### 4.3 Hazard Handling

A hazard unit was created to handle the various hazards that arise from pipelining.

**Data Hazard**
when a source register in Execute matches the destination register in Memory or Writeback, the newer value is forwarded to the ALU via two forwarding MUXes:

| `ForwardAE/BE` | Source |
|---|---|
| `10` | `ALUResultM` |
| `01` | `ResultW` |
| `00` | Register file |

Memory has priority over Writeback, and x0 is never forwarded. 

**Load Hazard**
Load instructions require one extra cycle before their data becomes available.  A stall is thus needed. 
The hazard unit detects when a load is in Execute and the instruction in Decode reads its destination register. 

```verilog
lwStall = ResultSrcE_0 & ((Rs1D == RdE) | (Rs2D == RdE));
StallF = lwStall;
StallD = lwStall;
```

StallF and StallD freeze the PC and the F/D register, and FlushE puts a bubble into Execute. On the next cycle, the loaded value can be forwarded from Writeback.


**Control Hazard**
Branches and jumps are resolved in the Execute stage. If a branch or jump is taken (determined by PCSrcE), F/D and D/E registers are flushed to remove the wrongly fetched instruction

```verilog
FlushD = PCSrcE != 2'b00;
FlushE = lwStall | PCSrcE != 2'b00;
```

## 5. Data Cache

### 5.1 Overview

Computer memory is generally built from DRAM chips. To date, the DRAM access time is one to two orders of magnitude slower than the processor cycle time (tens of nanoseconds, compared to less than one nanosecond) (Harris & Harris, Section 8.1). To address this, we implement a cache, a faster but smaller memory, where frequently used data are stored. We explored two types of caches: direct-mapped cache and 2-way set-associative cache.

|                    | Direct-mapped | 2-way set-associative |
|--------------------|:-------------:|:---------------------:|
| Capacity C         | 256 B (64 words) | 256 B (64 words) |
| Block size b       | 16 B (4 words) | 16 B (4 words) |
| Ways N             | 1 | 2 |
| Sets S             | 16 | 8 |
| Blocks B = S × N   | 16 | 16 |
| Replacement        | — (one place per block) | LRU (one use bit per set) |

Both caches follow the same policies: 

| Situation | Policy |
|---|---|
| Store hit | **Write-back**: write the cache line only and set `dirty = 1` |
| Store miss | **Write-allocate**: fetch the block from main memory, then write into it |
| Load miss | Fetch the block into the cache (`dirty = 0`) |
| Evicting a line | If it is valid **and** dirty, write it back to main memory at its **old** address (stored tag) |
| Choosing a victim (2-way) | An empty way if there is one, otherwise the **least recently used** way |

Write-back was chosen over write-through so that the repeated stores to the same block (e.g. incrementing a PDF bin) cost one memory write on eviction instead of one per store.

### 5.2 Usage

The 2-way set-associative cache is implemented in the pipelined CPU on `main` because it had the higher hit rate in every test ([5.4](#54-key-results)). Both versions are on the `cache` branch (single-cycle CPU).

### 5.3 Implementation

Snippets are from the 2-way cache; the direct-mapped cache is identical without the `[way]` index and LRU.

#### 5.3.1 Storage

Each line (one way of a set) stores a valid bit, a dirty bit, a tag and a 128-bit block.

`[SETS][2]`: the first index is the set (8), and the second index is the way (2). 

```verilog
logic                   valid   [SETS][2];
logic                   dirty   [SETS][2];
logic [TAG_BITS-1:0]    tags    [SETS][2];
logic [BLOCK_BITS-1:0]  data    [SETS][2];
logic                   lru     [SETS];     // which way is least recently used
```

#### 5.3.2 Address split
```
| tag[16:7] | set[6:4] | offset[3:0] | // 2-way set-associative cache
| tag[16:8] | set[7:4] | offset[3:0] | // direct-mapped cache
```
The offset picks the byte within the 16-byte block, the set picks the row, and the tag is compared to find which block is stored there. 

#### 5.3.3 Hit detection and way selection
The tag is compared against both ways of the set: a hit in either way is a hit. An empty way is filled first, otherwise the least recently used way is evicted.
```verilog
// hit check: compare both ways
logic hit0, hit1;
assign hit0 = tag == tags[set][0] && valid[set][0];
assign hit1 = tag == tags[set][1] && valid[set][1];
assign hit = hit0 || hit1;

/*  which way this access uses
    hit  -> the way that hit
    miss -> the victim: an empty way if there is one, otherwise the LRU way */
logic victim, way;
assign victim = !valid[set][0] ? 0 : !valid[set][1] ? 1 : lru[set];
assign way = hit? hit1 : victim; // on a hit, hit1 is 1 if way 1 hit and 0 if way 0 hit, so it is the way number
```

#### 5.3.4 Loads

The cache first chooses which 16-byte block the load reads from: the cached line on a hit, or the block arriving from main memory on a miss. On a miss, main memory is read at the start of the block (`mem_raddr`, offset set to 0), so the load gets its data in the same cycle that the block is brought into the cache.
```verilog
assign block = hit == 1 ? data[set][way] : mem_rdata;
assign mem_raddr = {tag, set, {OFFSET_BITS{1'b0}}}; // block-aligned address
```

The offset then picks the bytes out of the block. `block[8*offset +: 8]` means "8 bits starting at bit 8 x offset", i.e. byte number `offset` of the block (little-endian).
```verilog
assign rd_byte = block[8*offset +: 8];
assign rd_half = block[8*offset +: 16];
assign rd_word = block[8*offset +: 32];
```

`funct3` selects the size and the sign/zero extension (`lb`, `lh`, `lw`, `lbu`, `lhu`).
Unused funct3 values fall back to `lw`.

#### 5.3.5 Stores

A store changes only 1, 2 or 4 bytes of the 16-byte block. The cache builds `new_block`, a copy of `block` with just those bytes replaced. The rest of the block remains the same.

The same `[8*offset +: 8]` selection as loads is used. Refer to [5.3.4 Loads](#534-loads).
```verilog
always_comb begin
    new_block = block;
    case (funct3)
        3'b000: new_block[8*offset +: 8]  = WriteData[7:0];   // sb
        3'b001: new_block[8*offset +: 16] = WriteData[15:0];  // sh
        3'b010: new_block[8*offset +: 32] = WriteData[31:0];  // sw
        default: ;
    endcase
end
```

`new_block` is only *computed* here. It is written into the cache at the clock edge, thus `always_comb` is used and not `always_ff`. Any other `funct3` leaves the block unchanged. On a store miss, `block` is the block fetched from main memory, so the store is merged into the freshly fetched block. 

#### 5.3.6 Write-back

A store only updates the cache (write-back policy). After a store, the cache line is newer than main memory, and the **dirty bit** records that. When a miss needs to reuse that line for a different block, the changes would be lost if the line were simply overwritten. So a **valid** and **dirty** line must be written back to main memory first. 

A clean line can be overwritten straight away, since main memory already has the same data; an empty line has nothing to save. This implements the *Evicting a line* row of the table in [5.1 Overview](#51-overview).

```verilog
assign mem_we       = (MemRead || MemWrite) && !hit && valid[set][victim] && dirty[set][victim];    // evicting a dirty line: write it back
assign mem_wdata    = data[set][victim];                                                            // the old dirty block
assign mem_waddr    = {tags[set][victim], set, {OFFSET_BITS{1'b0}}};                                // to its old address
```

**Write-back goes to the old address**: `mem_waddr` uses `tags[set][victim]`, the tag stored with the old line, not `tag` from the current address. Using the current tag would write the old data to the new block's address and corrupt memory. `DirtyLineWrittenBackOnEviction` (in both cache testbenches) tests this. 


On a miss, main memory reads the new block (`mem_raddr`, from 5.3.4) and writes the old block (`mem_waddr`) in the same cycle. They are always different addresses, because the victim has a different tag. `ReadAndWriteSameCycle` in the `main_memory` testbench tests this. Fewer evictions of dirty lines is why the 2-way cache does 63-65% fewer write-backs (see [5.4](#54-key-results)). 

#### 5.3.7 Updating the cache

All cache state changes here, on the rising edge, and only for real loads and stores (`if (MemRead || MemWrite)`). 

| Case | What happens at the clock edge |
|---|---|
| No load or store | Nothing changes: the `if (MemRead \|\| MemWrite)` skips everything |
| Load hit | Only the LRU bit is updated |
| Load miss | The line is filled from main memory: `tags = tag`, `valid = 1`, `data = block` (the fetched block), `dirty = 0` |
| Store hit | The line is overwritten with `new_block` and `dirty = 1` |
| Store miss | **Both** `if`s run: the line is filled, then the store writes `new_block`. The later `<=` wins, so the line ends up holding the merged block with `dirty = 1` (write-allocate) |
| Any load or store | `lru[set] <= !way`: the way just used becomes most recently used, so the other way becomes the LRU |

#### 5.3.8 Integration into the pipeline
The cache sits in the **Memory stage** and replaces `data_memory`. Its inputs come from the E/M pipeline register: `addr = ALUResultM[16:0]`, `WriteDataM`, `MemWrite = MemWriteM`, `funct3 = funct3M`. Its output `ReadDataM` goes to the M/W register. 

`MemRead = (ResultSrcM == 2'b01)`: A load is the only instruction whose result comes from memory, so this marks real loads. Without it, every instruction's ALU result would look like a memory access to the cache.  

`main_memory` sits behind the cache and moves whole 16-byte blocks. It's 128 KB, with `data.hex` loaded at `0x10000`. 

Misses are served in the same cycle (see [5.6](#56-limitations)), so the hazard unit needed no changes.

Sizes (`OFFSET_BITS`, `SET_BITS`) are set once in `top.sv` and passed to both modules.

### 5.4 Key results

| Data | Hit rate: direct-mapped | Hit rate: 2-way | AMAT: direct-mapped | AMAT: 2-way |
|---|:---:|:---:|:---:|:---:|
| Gaussian | 92.62% | **96.73%** | 8.38 cycles | **4.27 cycles** |
| Noisy | 89.66% | **96.07%** | 11.34 cycles | **4.93 cycles** |
| Triangle | 92.15% | **96.55%** | 8.85 cycles | **4.45 cycles** |

We assume a 1-cycle hit and a 100-cycle miss. The 2-way cache cuts misses by 56-62% and write-backs by 63-65% on every file, and roughly halves AMAT. Full counts, write-backs, compulsory-miss bound and screenshots are in [docs/cache_README.md](docs/cache_README.md).

### 5.5 Testing

The cache was verified at two levels.

**Unit tests** (`unit_tb/tests/`) test each module through a small wrapper that connects the cache to main memory and exposes the write-back signals:

| Testbench | Tests | What is checked |
|---|:---:|---|
| `main_memory_tb.cpp` | 7 | Preload from `data.hex`, block read/write, neighbouring blocks unchanged, write enable, read and write in the same cycle |
| `dm_cache_wrap_tb.cpp` | 13 | Miss then hit, whole-block fetch, all load sizes and signs, store merge, write-allocate, write-back to the old address, no write-back for clean or empty lines, textbook Examples 8.7, 8.9 and 8.12 |
| `sa2_cache_wrap_tb.cpp` | 16 | As above, plus two conflicting blocks fitting in one set (Example 8.8), empty way filled first, LRU replacement (Example 8.10) and LRU updated on hits |

To check that the tests actually detect faults, the caches were deliberately broken one bug at a time (write-back of the new block instead of the old one, write-back to the new address, missing dirty check, wrong sign extension, load misses marked dirty, reversed LRU update). Every bug was caught.

**Integration tests:** all 14 CPU tests in `integration_tb` pass with either cache, giving the expected `a0`.

To run the cache unit tests:
```shell
cd unit_tb
./doit.sh tests/main_memory_tb.cpp tests/dm_cache_wrap_tb.cpp tests/sa2_cache_wrap_tb.cpp
```
To run the CPU with the direct-mapped cache instead, change `sa2_cache` to `dm_cache` and `SET_BITS` from 3 to 4 in `rtl/top.sv`.

### 5.6 Limitations

- **No miss penalty in simulation.** Main memory is read asynchronously, so a miss is served in the same cycle as a hit and the pipeline never stalls. The cache therefore does not change the CPU's cycle count; this is why the AMAT figures in [5.4](#54-key-results) use an *assumed* 100-cycle miss penalty. A real cache would stall the pipeline (via the hazard unit) until main memory returns the block.
- **Small cache (256 bytes).** The size was chosen so that conflict misses are visible with the PDF program and the difference between direct-mapped and 2-way is clear. A real L1 data cache is typically several kilobytes.

## 6. Branch Prediction

### 6.1 Overview

With our base pipeline design, control hazards result in a flush during every branch or jump instruction. To address this, we implement a dynamic branch predictor: a **Branch Target Buffer (BTB)** with a **2-bit saturating counter** per entry, which predicts whether a branch is taken and where it goes during the Fetch stage, such that a correctly predicted taken branch causes no extra cycles. 


<img src="media/Branch_fsm.png"/>
Figure taken from Harris & Harris,
Digital Design and Computer Architecture: RISC-V Edition, © Morgan Kaufmann.

### 6.2 Branch Target Buffer 

The BTB is created as an array of structs. The size of the BTB depends on the size parameter, N. We set N = 8, so the BTB is 2<sup>8</sup> = 256 entries.
```verilog
typedef struct packed {
        logic [31:0] pc;        // pc of branch instruction
        logic [31:0] target;    // target of branch
        my_state state;        // taken/not taken state
        logic valid;            // valid bit 
    } btb_entry_t;

btb_entry_t btb [2 ** N];

```
The states are defined as such:

```verilog
typedef enum logic[1:0] {STRONGLY_NOT_TAKEN, WEAKLY_NOT_TAKEN, WEAKLY_TAKEN, STRONGLY_TAKEN} my_state;
```

### 6.3 Prediction (Fetch Stage)

The BTB is indexed using bits [9:2] PCF. If there is a hit (PCF matches with the pc saved in the entry and the valid bit is 1), we make a prediction based on the state, where the next pc is predicted as the target in the entry if state is Strongly Taken or Weakly Taken. In all other cases, the next pc is predicted as PCF + 4.

The next PC is then assigned as the prediction from the branch predictor, unless we need to recover from a misprediction, in which case next PC is assigned as the actual PC taken from the branch.



### 6.4 Updating the BTB (Execute Stage)

The BTB is updated whenever a branch or jump instruction is in the execute stage, where we know the actual outcome of the instruction. The BTB is indexed by PCE. 

If there is a hit, the entry's state is updated according to the FSM and the target is updated. 

In the case of a miss, a new entry is created only if the branch was taken.

|Lookup Outcome | Action|
|---|---|
|Hit| Update entry state according to FSM, update entry target|
|Miss| Create new entry if branch is taken, initialising state as Weakly Taken|

### 6.5 Misprediction Handling

During the Execute stage, the branch unit gives the actual outcome of the branch instruction, which gives the correct next PC. This is checked against the prediction. If the prediction is wrong, the fetch stage will set the next PC as the correct next PC and the hazard unit flushes the wrong instruction.

```verilog
FlushD = MispredictE;
FlushE = lwStall | MispredictE;
```


### 6.6 Testing and Results

On top of a unit testbench to ensure the branch prediction was logically correct, we ran the tests in the provided test suite which involved long loops: `1_addi_bne` and `5_pdf`. Additional metrics were added to the testbench and it was run against the baseline pipelined cpu without branch prediction. 


To run the test on main :
```shell
cd integration_tb
./doit.sh tests/top_tb.cpp
```



The results obtained are below:
### Cycles and CPI

| Program | Instructions | Cycles (No Prediction) | CPI (No Prediction) | Predictor Cycles (With Prediction) | CPI (With Prediction) | Speedup |
|---|---:|---:|---:|---:|---:|---:|
| `1_addi_bne` | 766 | 1,277 | 1.667 | 771 | 1.007 | 1.66× |
| `5_pdf (gaussian)` | 124,708 | 187,448 | 1.503 | 155,718 | 1.249 | 1.20× |
| `5_pdf (triangle)` | 317,036 | 475,940 | 1.501 | 396,128 | 1.249 | 1.20× |
| `5_pdf (noisy)` | 205,908 | 309,248 | 1.502 | 257,218 | 1.249 | 1.20× |

### Mispredictions

| Program | Pipeline mispredicts | Predictor mispredicts | Mispredicts avoided | Cycles saved | 2 × avoided |
|---|---:|---:|---:|---:|---:|
| `1_addi_bne`| 254 | 2 | 252 | 506 | 504 |
| `5_pdf (gaussian)` | 15,879 | 14 | 15,865 | 31,730 | 31,730 |
| `5_pdf (triangle)` | 39,920 | 14 | 39,906 | 79,812 | 79,812 |
| `5_pdf (noisy)` | 26,029 | 14 | 26,015 | 52,030 | 52,030 |


The cycle count was obtained by running these tests on the single-cycle CPU, which has a CPI of 1. In the base pipeline design, which always assumes the branch is not taken, each taken branch or jump flushes 2 cycles; therefore each mispredict results in 2 cycles saved. 

Even with the branch prediction, the pdf test still has a CPI of around 1.25 due to load-use stalls from its `lbu` instructions

The results clearly show that the branch prediction works well and significantly speeds up the program execution of our pipelined CPU. 

### 6.7 Limitations

Branch prediction does not work well for `jalr`, since it jumps to a register value which typically changes each time. In our rtl, we decide to ignore `jalr` in our branch predictor. 

## 7. FPGA (DE10-Lite)

### 7.1 Overview
In order to run the processor on real hardware and not just in Verilator, we decided to port our design onto a DE10-Lite FPGA with Quartus Prime Lite 20.1. Since we had no experience working with an FPGA, we sought the help of our friends in EEE. They assisted us with the installation and set up of Quartus, the creation of the project and the pin assignments. The FPGA code is in [`fpga/`](fpga/): the Quartus project in `fpga/quartus/`, and the board wrapper plus the FPGA versions of five shared modules in `fpga/rtl/`. The FPGA memories are read on the falling edge, which changes their timing, so `rtl/` keeps the simulation versions and the Quartus project uses `fpga/rtl/` for `top.sv`, `sa2_cache.sv`, `main_memory.sv` and `instruction_memory.sv`. Every other module is shared with simulation. 

We ran the F1 program and PDF program with all three datasets on the FPGA and the result in `a0` appears on the 7-segment displays and the LEDs. 

### 7.2 Board wrapper 

`fpga_top.sv` connects the board's 50 MHz clock (`MAX10_CLK1_50`), buttons, LEDs and 7-segment displays to the CPU, so that `top.sv` could be used unchanged. The CPU is instantiated with `BTB_BITS = 4` (16-entry BTB instead of 256 in simulation) to save logic, and `PROG_FILE = "program.hex"`. 

| Board signal | Use |
| --- | --- |
| `MAX10_CLK1_50` | 50 MHz clock, divided down for the CPU |
| `KEY[0]` | reset (active low, so it's inverted) |
| `HEX0` - `HEX4` | `a0[15:0]` in decimal |
| `HEX5`| off (`8'hFF`, since segments are active low) |
| `LEDR[9:0]` | `a0[9:0]` in binary | 

### 7.3 Clock divider

We set `DIV_BITS` to 14 to make the clock slower, so that display changes were visible. The CPU clock is the top bit of a 14-bit counter, so `cpu_clk =` 50 MHz / 2^14 ≈ 3.05 kHz. 

```verilog
localparam int DIV_BITS = 14;

logic [DIV_BITS-1:0] div = '0;
always_ff @(posedge MAX10_CLK1_50)
    div <= div + 1'b1;
logic cpu_clk;
assign cpu_clk = div[DIV_BITS-1];
```

### 7.4 Memories -> Block RAM

The MAX10's M9K block RAM only supports synchronous reads. The simulation memories are read asynchronously, so Quartus would build them from registers and logic. Hence, `instruction_memory` and `main_memory` were changed to read on the falling edge. The data is ready by the next rising edge, so the pipeline sees it within the same cycle. Without block RAM, the 128 KB main memory would require over 1 million flip-flops. The chip only contains around 50k logic elements (LEs), so it would not fit. 

```verilog
always_ff @(negedge clk) begin
    rdata <= mem[raddr[ADDR_WIDTH-1:OFFSET_BITS]];
    if (we)
        mem[waddr[ADDR_WIDTH-1:OFFSET_BITS]] <= wdata;
end
```

**Loading data**: In simulation, `data.hex` is read byte by byte from address `0x10000` and packed into 16-byte blocks with two loops. Quartus unrolls these loops during compilation (131,072 iterations), so for synthesis `main_memory` instead loads `data_blocks.hex`, which already contains one block per line with byte 0 on the right, starting at block `0x1000` (`0x10000 / 16`). `` `ifdef VERILATOR `` selects the loader, so the simulation and FPGA builds use the same memory module. 

**Tests**: The `main_memory`, `dm_cache_wrap` and `sa2_cache_wrap` testbenches were updated for the falling edge and all passed (7/7, 13/13 and 16/16). 

### 7.5 Display (BCD)

`a0` is a 32-bit binary number. For better readability, we converted the bottom 16 bits to five decimal digits, shown on `HEX0` to `HEX4`.

`a0[15:0]` -> `bin2bcd_16` -> five 4-bit BCD digits -> five `hex7seg` -> `HEX0` - `HEX4`

**`bin2bcd_16`** [`fpga/rtl/bin2bcd_16.sv`](fpga/rtl/bin2bcd_16.sv)

`bin2bcd_16` is the course-provided converter by Peter Cheung (v2.0), used unchanged. It implements the shift-and-add-3 (double dabble) algorithm. The 16 input bits are shifted left one at a time into a 36-bit register (16 input bits plus 5 digits x 4 bits). Before each shift, any BCD digit that is ≥ 5 gets 3 added (a digit ≥ 5 becomes ≥ 10 when shifted; adding 3 first makes it carry into the next digit correctly). After 16 shifts, each 4-bit group holds one decimal digit. This is purely combinational (`always_comb`), so the display updates in the same cycle `a0` changes. 

**`hex7seg`** [`fpga/rtl/hex7seg.sv`](fpga/rtl/hex7seg.sv)

A `case` statement maps each digit 0-F to an 8-bit segment pattern. Since it is active low, `0` turns a segment on. It covers A-F even though BCD only produces 0-9, meaning it can also show `a0` in hex. 

The PDF results (15363, 25513 and 39404) all fit in 16 bits. 5 digits are enough for the 16-bit maximum of 65535. 

### 7.6 Reset

`rst` resets the processor state but deliberately leaves the cache and main memory untouched, as in a real system where RAM keeps its contents through a reset. Clearing memory would erase the input data, which can only be reloaded by reconfiguring the FPGA, and invalidating the cache alone would discard dirty lines. The PDF program clears its own histogram in `init`, so it produces the same result after every reset.

#### 7.6.1 KEY0

The DE10-Lite buttons read a `0` when pressed, so they're inverted: `rst = ~KEY[0] | ...`.

| Clears | Does not clear |
| --- | --- |
| PC back to `0xBFC00000` (`fetch_stage`) | cache |
| pipeline registers | main memory |
| BTB (`branch_predictor`) | |
| register file | |

During the testing of the FPGA, we realised that pressing KEY0 restarted the program, but the display stayed at 15363, so it appeared as if the reset did nothing. The register file had no reset, so `a0` kept its old value until the program wrote to it again. We implemented a synchronous clear on the falling edge (the same edge the register file writes on).

```verilog
always_ff @(negedge clk)
    if (rst)
        for (int i = 0; i < 2**ADDR_WIDTH; i++)
            reg_file[i] <= '0;
    else if (we3 && ad3 != 0)
        reg_file[ad3] <= wd3;
```
Pressing KEY0 now shows `00000` again. The result appears once the program finishes. 

The register-file reset was added by Gregory.

#### 7.6.2 Power-on reset

At first, programs only ran correctly on the board after pressing KEY0. In simulation, the testbench holds `rst` high for 10 cycles before the program starts (`integration_tb/tests/cpu_testbench.h`), but on the FPGA nothing pulses `rst` after programming. Flip-flops power up as 0, so the PC would start at `0x00000000` instead of `0xBFC00000` and fetch from outside the program. We implemented a 4-bit counter running on `cpu_clk`, which keeps `rst` high for the first 15 CPU cycles, then releases it. This plays the same role as the testbench's reset.

```verilog
logic [3:0] pwr_rst_cnt = '0;
always_ff @(posedge cpu_clk)
    if (pwr_rst_cnt != 4'hF)
        pwr_rst_cnt <= pwr_rst_cnt + 1'b1;
assign rst = ~KEY[0] | (pwr_rst_cnt != 4'hF);
```

`= '0` works because on the MAX 10, a register's initial value is loaded when the FPGA is configured, so the counter starts at 0. This is an FPGA feature: a real silicon chip (ASIC) would not do it. This also runs on `cpu_clk`, not the 50 MHz clock, so the CPU is held in reset for several of its own clock edges. 15 cycles at around 3 kHz is about 5 ms, which is unnoticeable. 

### 7.7 Results

We ran the F1 program and the PDF program with Gaussian, Noisy and Triangle datasets. All gave the same results as simulation. The F1 program lights `LEDR` in sequence like the F1 start lights, and the PDF programs show their final sum on `HEX0`-`HEX4`.

**F1 Lights**

[F1 program on DE10-Lite](media/fpga/f1.mp4)

The random delay between each set of lights is distinguishable.

**PDF**

| Gaussian | Noisy | Triangle |
| --- | --- | --- |
| ![pdf_gaussian](media/fpga/pdf_gaussian_board.jpg) | ![pdf_noisy](media/fpga/pdf_noisy_board.jpg) | ![pdf_triangle](media/fpga/pdf_triangle_board.jpg) |
| [video](media/fpga/pdf_gaussian.mp4) | [video](media/fpga/pdf_noisy.mp4) | [video](media/fpga/pdf_triangle.mp4) |

The display shows `00000`, then a flicker during `display`, then the sum. The videos are truncated; they only show the end of each run. The run time of each dataset was measured with a stopwatch and the numbers matched the calculated values. 

| Program | `a0` (simulation) | DE10-Lite display | Approx. run time at 3.05 kHz |
| --- | ---: | ---: | ---: |
| PDF, Gaussian | 15363 | 15363 | ~51 s |
| PDF, Noisy | 25513 | 25513 | ~84 s |
| PDF, Triangle | 39404 | 39404 | ~130 s |
| F1 | light sequence | light sequence on `LEDR` | - |

Simulation values from [verify.cpp](integration_tb/tests/verify.cpp). Run times are approximate: section 6 cycle counts / 3052 Hz, and the board's 16-entry BTB may change them slightly and were confirmed with a stopwatch on the board.

**Resource usage**

| Resource | Usage |
| --- | ---: |
| LEs | 8,474 / 49,760 (17%) |
| Registers | 4,904 |
| Memory bits | 1,081,344 / 1,677,312 (64%) |
| Pins | 71 / 360 |

![Flow summary](media/fpga/fpga_flow_summary.png)

The memory bits exactly equal the 128 KB main memory plus 4 KB instruction memory, confirming both are in M9K block RAM, while only 17% of the LEs are used.

### 7.8 Building the FPGA project

**Building:** From the `RISC-V CPU` folder (Quartus on Windows, toolchain in WSL), generate the two memory files, then compile and program:
```bash
./integration_tb/assemble.sh integration_tb/asm/5_pdf.s && cp integration_tb/program.hex fpga/quartus/
cp integration_tb/reference/gaussian.mem fpga/quartus/data.hex && cd fpga/quartus
awk '{s=""; for(i=NF;i>=1;i--){b=$i; if(length(b)<2) b="0" b; s=s b}; print toupper(s)}' data.hex > data_blocks.hex
```
Then open `fpga/quartus/fpga_de10.qpf` in Quartus, compile, and program `output_files/fpga_top.sof` onto the board with the Programmer (USB-Blaster, JTAG). The `.hex` files are git-ignored and built into the bitstream, so changing the program or dataset means regenerating them and recompiling.

### 7.9 Limitations

KEY0 restarts the program but does not reload its data. Programs that modify their input need the board re-programmed.

The CPU clock (`div[13]`) is not constrained in `clk.sdc`, so the CPU's maximum frequency was not measured; the reported 285.71 MHz applies only to the 50 MHz divider logic. Adding a generated-clock constraint would give the real Fmax. Generating the clock from a counter bit is also not ideal practice; a PLL or a clock enable would be cleaner.


## 8. Verification and Results

Unit tests for single modules are described in sections [3.5](#35-testing), [4.2](#42-pipeline-architecture), [5.5](#55-testing) and [6.6](#66-testing-and-results). This section covers tests of the whole CPU: test programs that check the final value of `a0`, and the F1 and PDF programs running on the Vbuddy.

### 8.1 Test programs

Programs 1–5 come with the course. The team added programs 6–12 to test the instructions that programs 1–5 do not use, and the pipeline hazards. Each program combines all its checks into one number in `a0`, so any wrong step changes the final value.

| Program | What it checks | Expected `a0` |
|---|---|---|
| `6_alu_ops` | ALU instructions not used by programs 1–5 | 205 |
| `7_branches` | `beq`, `blt`, `bge`, `bltu` and `bgeu`, each with three pairs of values | 0x672A |
| `8_load_store` | `lb`, `lh`, `lhu`, `lw`, `sh` and `sw` | 0x8DBE6E2D |
| `9_auipc_jalr` | `auipc`, and `jalr` with a return address and an offset | 0xBFC0100F |
| `10_forwarding` | forwarding from the Memory and Writeback stages | 667 |
| `11_load_stall` | the one-cycle stall after `lw` | 124 |
| `12_flush` | flushing the two instructions after a taken branch, `jal`, `j` and `ret` | 333 |

Program 9 found a bug in the single-cycle CPU: a `jalr` that wrote the same register it read from jumped to the wrong address. The register file was written on the falling clock edge, so the new value replaced the old one before the PC was updated. The given programs only return with `ret`, which writes no register, so they never showed the bug. Gregory changed the single-cycle register file to write on the rising edge. The pipelined CPU keeps the falling-edge write, because its Decode stage must read a value written back in the same cycle.

Programs 10–12 test the hazard handling described in section 4.3. In program 10 each operand is forwarded from the Memory stage and from the Writeback stage. It also checks that the newer value is used when the same register is written twice in a row, that a write to x0 is never forwarded, and that `sw`, which writes no register, is never forwarded. Program 11 uses a loaded value in the very next instruction as either ALU operand, as the value of a store and in a branch. In program 12 the two instructions after each taken branch or jump add different amounts, so a missing flush shows in `a0`: 1444 instead of 333 if the first of the two is not flushed, and 2555 if the second is not.

### 8.2 Results

| Version | Branch | Test programs | F1 | PDF |
|---|---|---|---|---|
| Single-cycle | single-cycle | [6 of 6](integration_tb/evidence/single_cycle/test_results.txt) | [video](integration_tb/evidence/single_cycle/f1_video.mp4) | photos: [gaussian](integration_tb/evidence/single_cycle/pdf_gaussian.jpg), [noisy](integration_tb/evidence/single_cycle/pdf_noisy.jpg), [triangle](integration_tb/evidence/single_cycle/pdf_triangle.jpg) |
| Pipelined | pipeline | [6 of 6](integration_tb/evidence/pipeline/test_results.txt) | [video](integration_tb/evidence/pipeline/f1_video.mp4) | [photo](integration_tb/evidence/pipeline/pdf_gaussian.jpg) (gaussian) |
| Pipelined, with branch prediction and data cache | main | [14 of 14](integration_tb/evidence/main/test_results.txt) | [video](integration_tb/evidence/main/f1_video.mp4) | [photo](integration_tb/evidence/main/pdf_gaussian.jpg) (gaussian) |

On main the 14 tests are programs 1–12, with PDF run on all three data sets. On the pipeline branch the 6 tests are the five given tests and program 6. On both branches the four performance tests in `tests/top_tb.cpp` also pass, and section 6.6 discusses their cycle counts.

The single-cycle results were recorded before programs 7–9 existed. These three were added to the single-cycle branch later and pass there as well (9 of 9). The cache and the branch predictor were built on their own branches and then merged into main, so the main results cover them.

The final CPU was also run on the DE10-Lite FPGA, where all three PDF datasets gave the same `a0` as simulation: see [7.7](#77-results).

### 8.3 Notes on F1 and PDF

F1 starts by itself as soon as the program runs, which the project spec allows. The `trigger` input of the top module is not used, and the F1 testbench holds it at 0. The delays assume about 45 simulated cycles per second, which we measured with the Vbuddy connected. At that speed the lights come on about one second apart on the single-cycle CPU and on main, and about two seconds apart on the pipeline. On a faster or slower computer they change faster or slower.

The PDF curve moves right a little on each new screen, because one pass over the PDF array is slightly longer than the screen is wide. The gaussian photos show a screen with the whole curve. In the noisy and triangle photos, the run of zeros is where one pass ends and the next begins.

**PDF on the single-cycle CPU**

| Gaussian | Noisy | Triangle |
| --- | --- | --- |
| ![pdf_gaussian](integration_tb/evidence/single_cycle/pdf_gaussian.jpg) | ![pdf_noisy](integration_tb/evidence/single_cycle/pdf_noisy.jpg) | ![pdf_triangle](integration_tb/evidence/single_cycle/pdf_triangle.jpg) |

The given reference program shows bins 0 to 254 only, because its display loop stops when the index reaches 255. This looks like an off-by-one error in `pdf.s`. We left it unchanged, because bin 255 is 0 in all three data sets, so it affects neither the plots nor the expected values.

### 8.4 How to run

Run these inside `integration_tb` (on the single-cycle and pipeline branches, the folder was called `official_tb`). The Vbuddy scripts also need the usual `vbuddy.cfg` file with the serial port.

```bash
./doit.sh                         # every test in tests/
./f1.sh                           # F1 on the Vbuddy
./pdf.sh                          # PDF of the Gaussian data on the Vbuddy
cp reference/noisy.mem data.hex   # other data (or triangle.mem), after pdf.sh has built the model
obj_dir/Vtop
```

### 8.5 Limitations

- **Programs 7–12 were not run on the pipeline branch.** That branch has only programs 1–6, the six tests listed for it in [8.2](#82-results). It also flushes after every taken branch or jump, while main flushes only after a misprediction, so program 12 passing on main does not show that the pipeline branch flushes correctly.
- **F1 and the PDF plots are checked by eye.** No test checks the F1 light sequence, and each PDF test checks one value of `a0` after a fixed number of cycles, not the curve on the screen. The videos and photos linked in [8.2](#82-results) are the evidence for both.

## 9. Team Contributions

### 9.1 Single-Cycle CPU
| Task | Gregory | Ivan | Hanns | Sijie |
|---|---|---|---| ---|
| Register File | ✓ | | | |
| ALU | ✓ | | | |
| Program counter and related adders | ✓ | | |
| `top.sv` wiring | ✓ |||
| Control unit (main and ALU decoder) | | | ✓ | |
| Immediate extend | | | ✓ | |
| Branch decision unit | | | ✓ | |
| Data memory unit | | ✓ | | |
| Unit testbenches| ✓| ✓ | ✓ | |
| Integration testbenches| | ✓ | | ✓|
| Instruction tests (programs 7–9) | | | | ✓ |
| F1 Program | | | | ✓ |
| `f1.sh` and `pdf.sh` run scripts | | | | ✓ |
| Test results and evidence | | | | ✓ |

### 9.2 Pipeline CPU (with extensions)
| Task | Gregory | Ivan | Hanns | Sijie |
|---|---|---|---| ---|
| Pipeline register (stall and flush) | | | ✓ | |
| Pipeline stages (Fetch, Decode, Execute, Writeback) | | | ✓ | |
| Pipelined `top.sv` wiring | | | ✓ | |
| Hazard unit | ✓| |  | |
| Branch Prediction| ✓| |  | |
| Data cache (2-way set-associative and direct-mapped cache) | | ✓ | | |
| Main memory (block-based) | | ✓ | | |
| Cache integration into the CPU | ✓ | ✓ | | |
| Unit testbenches |  ✓| ✓| ✓ | |
| Integration testbenches| | | | ✓|
| Pipeline hazard tests (programs 10–12) | | | | ✓ |
| F1 Program | | | | ✓|
| `f1.sh` and `pdf.sh` run scripts | | | | ✓ |
| Test results and evidence | | | | ✓ |

### 9.3 FPGA Porting
| Task | Gregory | Ivan | 
|---|---|---|
| Quartus project setup| ✓|✓ | 
| RTL modifications| |✓ | 
| Testing and debugging| ✓|✓ | 



## 10. AI Usage Declaration 

We used AI (Claude) for research on the stretch goals (branch prediction and the FPGA port), for debugging hints on errors Verilator didn't catch, for edge-case test ideas, and for help with Git. We asked for hints rather than code, and the RTL was written by the team. My own use is described in [my personal statement](individual%20statements/Ivan.md#5-ai-declaration).