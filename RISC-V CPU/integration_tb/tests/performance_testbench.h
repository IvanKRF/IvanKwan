#pragma once

#include "cpu_testbench.h"

#define MAX_SIM_CYCLES 10000

class PerfTestBench : public ::CpuTestbench {
   public:

    // Runs the simulation for a clock cycle, evaluates the DUT, dumps waveform.
    void runSimulation(int cycles = 1, int expected_val = 0) {
        int mispredicts = 0;
        for (int i = 0; i < cycles; i++) {
            for (int clk = 0; clk < 2; clk++) {
                top_->eval();
                tfp_->dump(2 * ticks_ + clk);
                top_->clk = !top_->clk;
                
            }
            if (top_->MispredictE) mispredicts++;
             ticks_++;

             if (top_->a0 == expected_val) {
                 std::cout << "cycles: " << i + 1 << std::endl;
                 std::cout << "mispredicts: " << mispredicts
                           << std::endl;
                return;
             }

             if (Verilated::gotFinish()) {
                exit(0);
             }
        }
    }
};
