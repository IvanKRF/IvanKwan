#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class DecodeStageTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->clk = 0;
        top->InstrD = 0;
        top->RegWriteW = 0;
        top->RdW = 0;
        top->ResultW = 0;
    }

    // register file writes on the falling edge
    void writeReg(int rd, uint32_t value)
    {
        top->RegWriteW = 1;
        top->RdW = rd;
        top->ResultW = value;
        top->clk = 1;
        top->eval();
        top->clk = 0;
        top->eval();
        top->RegWriteW = 0;
    }
};

// add x3, x1, x2
TEST_F(DecodeStageTestbench, Add)
{
    writeReg(1, 100);
    writeReg(2, 25);
    top->InstrD = 0x002081B3;
    top->eval();

    EXPECT_EQ(top->RD1D, 100u);
    EXPECT_EQ(top->RD2D, 25u);
    EXPECT_EQ(top->RdD, 3);
    EXPECT_EQ(top->RegWriteD, 1);
}

// addi x5, x1, -3
TEST_F(DecodeStageTestbench, Addi)
{
    top->InstrD = 0xFFD08293;
    top->eval();

    EXPECT_EQ(top->ImmExtD, 0xFFFFFFFDu);
    EXPECT_EQ(top->ALUSrcBD, 1);
}

// sw x2, 8(x1)
TEST_F(DecodeStageTestbench, Sw)
{
    top->InstrD = 0x0020A423;
    top->eval();

    EXPECT_EQ(top->MemWriteD, 1);
    EXPECT_EQ(top->RegWriteD, 0);
    EXPECT_EQ(top->ImmExtD, 8u);
}

TEST_F(DecodeStageTestbench, A0)
{
    writeReg(10, 42);
    EXPECT_EQ(top->a0, 42u);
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
