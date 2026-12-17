# IvanGit

Hello, I'm Ivan Kwan, an Electronic & Information Engineering student. This repo collects my projects, from CPU design in SystemVerilog to systems programming in C. Each folder is a self-contained project with its own README covering the design, how to build it, and what I built.

## Projects

| Project | What it is | Tech |
|---|---|---|
| [**RISC-V CPU**](RISC-V%20CPU/) | A 5-stage pipelined RV32I processor with a 2-way set-associative data cache and 2-bit branch prediction, running on a DE10-Lite FPGA. Team of four. I built the memory hierarchy and caches, and ported the CPU to the FPGA. | SystemVerilog, Verilator, C++ / GoogleTest, Quartus |
| [**Unix Shell**](Unix%20Shell/) | A Unix shell written from scratch: pipelines, redirection, subshells, a line editor with history and tab completion, globbing, and Ctrl+C handling. Pair project. I built `cd`, subshells, combined redirection, globbing, quoting and Ctrl+C handling. | C, POSIX (`fork`, `exec`, `pipe`, `termios`) |
| [**Multi-threaded chatroom**](Multi-threaded%20chatroom/) | A UDP chat server with a thread pool, chat rooms and history, plus a split-screen terminal client. Pair project. I built the client and its terminal UI. | C, POSIX threads, UDP sockets |

## Highlights

- **RISC-V CPU:** branch prediction gives up to a **1.66× speedup**, and the 2-way cache reaches a **96–97% hit rate**. The design runs on real hardware, with results matching simulation.
- **Unix Shell:** handles commands like `cat < in.txt | sort | head -3 > out.txt` and nested subshells such as `(cd src ; ls *.c) | wc -l`.
- **Multi-threaded chatroom:** a producer-consumer thread pool, reader-writer locking with a fixed lock order, and a client that never hangs on exit.
