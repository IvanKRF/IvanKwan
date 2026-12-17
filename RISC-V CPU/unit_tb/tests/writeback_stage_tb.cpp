#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class WritebackStageTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->ALUResultW = 1;
        top->ReadDataW = 2;
        top->PCPlus4W = 3;
        top->ResultSrcW = 0;
    }
};

TEST_F(WritebackStageTestbench, ResultMux)
{
    top->ResultSrcW = 0;
    top->eval();
    EXPECT_EQ(top->ResultW, 1u);

    top->ResultSrcW = 1;
    top->eval();
    EXPECT_EQ(top->ResultW, 2u);

    top->ResultSrcW = 2;
    top->eval();
    EXPECT_EQ(top->ResultW, 3u);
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
