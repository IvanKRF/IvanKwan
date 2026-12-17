#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class PipelineRegTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->clk = 0;
        top->rst = 0;
        top->en = 1;
        top->clr = 0;
        top->d = 0;
    }

    void tick()
    {
        top->clk = 0;
        top->eval();
        top->clk = 1;
        top->eval();
    }
};

TEST_F(PipelineRegTestbench, Load)
{
    top->d = 0x12345678;
    tick();
    EXPECT_EQ(top->q, 0x12345678u);
}

TEST_F(PipelineRegTestbench, Stall)
{
    top->d = 5;
    tick();
    top->en = 0;
    top->d = 9;
    tick();
    EXPECT_EQ(top->q, 5u);
}

TEST_F(PipelineRegTestbench, Flush)
{
    top->d = 5;
    tick();
    top->clr = 1;
    tick();
    EXPECT_EQ(top->q, 0u);
}

TEST_F(PipelineRegTestbench, Reset)
{
    top->d = 5;
    tick();
    top->rst = 1;
    top->eval();
    EXPECT_EQ(top->q, 0u);
}

int main(int argc, char **argv)
{
    top = new Vdut;
    tfp = new VerilatedVcdC;

    Verilated::traceEverOn(true);
    top->trace(tfp, 99);
    tfp->open("waveform.vcd");

    testing::InitGoogleTest(&argc, argv);
    auto res = RUN_ALL_TESTS();

    top->final();
    tfp->close();

    delete top;
    delete tfp;

    return res;
}
