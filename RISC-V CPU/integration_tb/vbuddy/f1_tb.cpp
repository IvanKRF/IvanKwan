#include "Vtop.h"
#include "verilated.h"

#include "vbuddy.cpp"  // include vbuddy code
#define MAX_SIM_CYC 100000

int main(int argc, char **argv, char **env)
{
    int simcyc;  // simulation clock count
    int tick;    // each clk cycle has two ticks for two edges

    Verilated::commandArgs(argc, argv);
    // init top verilog instance
    Vtop *top = new Vtop;

    // init Vbuddy
    if (vbdOpen() != 1)
        return (-1);
    vbdHeader("F1 Lights");

    // initialize simulation inputs
    top->clk = 1;
    top->rst = 1;
    top->trigger = 0;

    // run simulation for MAX_SIM_CYC clock cycles
    for (simcyc = 0; simcyc < MAX_SIM_CYC; simcyc++)
    {
        // toggle clock
        for (tick = 0; tick < 2; tick++)
        {
            top->clk = !top->clk;
            top->eval();
        }

        // display a0 on the neopixel bar
        vbdBar(top->a0 & 0xFF);

        // set up input signals of testbench
        top->rst = (simcyc < 2); // assert reset for the first cycles
        vbdCycle(simcyc);

        if (Verilated::gotFinish() || vbdGetkey() == 'q')
            exit(0);
    }

    vbdClose(); // ++++
    exit(0);
}