#include "Vtop.h"
#include "verilated.h"

#include "vbuddy.cpp"  // include vbuddy code
#define MAX_SIM_CYC 2000000
#define PLOT_START 1000000  // the PDF has been built by this cycle
#define CYCLES_PER_BIN 3    // display loop: lbu, addi, bne

int main(int argc, char **argv, char **env)
{
    int simcyc;  // simulation clock count
    int tick;    // each clk cycle has two ticks for two edges
    int bincyc = 0; // cycles counted in the current bin；

    Verilated::commandArgs(argc, argv);
    // init top verilog instance
    Vtop *top = new Vtop;

    // init Vbuddy
    if (vbdOpen() != 1)
        return (-1);
    vbdHeader("PDF");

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

        // count cycles once the PDF has been built
        if (simcyc > PLOT_START)
            bincyc++;

        // plot a0 once per bin
        if (bincyc == CYCLES_PER_BIN)
        {
            vbdPlot(int(top->a0), 0, 255);
            vbdCycle(simcyc);
            bincyc = 0;
        }

        // set up input signals of testbench
        top->rst = (simcyc < 2); // assert reset for the first cycles

        if (Verilated::gotFinish() || vbdGetkey() == 'q')
            exit(0);
    }

    vbdClose(); // ++++
    exit(0);
}