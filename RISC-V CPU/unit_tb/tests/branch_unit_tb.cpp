/*
 *  Verifies the branch decision unit, exits with a 0 on success.
 *
 *  PCSrc: 00 = PC + 4, 01 = PC + imm (jal / taken branch), 10 = (rs1 + imm) & ~1 (jalr)
 *  Flags are computed from operands a, b the same way the ALU does.
 */

#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class BranchUnitTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->Branch = 0;
        top->Jump = 0;
        top->Jalr = 0;
        top->funct3 = 0;
        top->zero = 0;
        top->lt = 0;
        top->ltu = 0;
    }

    // set inputs, evaluate, return PCSrc
    int run(int branch, int jump, int jalr, int funct3, uint32_t a, uint32_t b)
    {
        top->Branch = branch;
        top->Jump = jump;
        top->Jalr = jalr;
        top->funct3 = funct3;
        top->zero = (a == b);
        top->lt = ((int32_t)a < (int32_t)b);
        top->ltu = (a < b);
        top->eval();
        return top->PCSrc;
    }

    // conditional branch: Branch = 1, Jump = 0, Jalr = 0
    int branch(int funct3, uint32_t a, uint32_t b) { return run(1, 0, 0, funct3, a, b); }
};

TEST_F(BranchUnitTestbench, Beq)
{
    EXPECT_EQ(branch(0b000, 5, 5), 0b01);
    EXPECT_EQ(branch(0b000, 5, 6), 0b00);
}

TEST_F(BranchUnitTestbench, Bne)
{
    EXPECT_EQ(branch(0b001, 5, 6), 0b01);
    EXPECT_EQ(branch(0b001, 5, 5), 0b00);
}

// 0xFFFFFFFF is -1 signed but huge unsigned, so signed and unsigned disagree
TEST_F(BranchUnitTestbench, BltBge)
{
    EXPECT_EQ(branch(0b100, 0xFFFFFFFF, 1), 0b01);  // blt: -1 < 1
    EXPECT_EQ(branch(0b100, 3, 3), 0b00);
    EXPECT_EQ(branch(0b101, 3, 3), 0b01);           // bge: equal counts
    EXPECT_EQ(branch(0b101, 0xFFFFFFFF, 1), 0b00);
}

TEST_F(BranchUnitTestbench, BltuBgeu)
{
    EXPECT_EQ(branch(0b110, 0xFFFFFFFF, 1), 0b00);  // bltu: huge < 1 is false
    EXPECT_EQ(branch(0b110, 1, 0xFFFFFFFF), 0b01);
    EXPECT_EQ(branch(0b111, 7, 7), 0b01);           // bgeu: equal counts
    EXPECT_EQ(branch(0b111, 1, 0xFFFFFFFF), 0b00);
}

TEST_F(BranchUnitTestbench, InvalidFunct3NotTaken)
{
    EXPECT_EQ(branch(0b010, 5, 5), 0b00);
    EXPECT_EQ(branch(0b011, 5, 5), 0b00);
}

// e.g. an add with funct3 = 000 and equal operands must not branch
TEST_F(BranchUnitTestbench, NotABranch)
{
    EXPECT_EQ(run(0, 0, 0, 0b000, 5, 5), 0b00);
}

TEST_F(BranchUnitTestbench, Jal)
{
    EXPECT_EQ(run(0, 1, 0, 0b000, 5, 6), 0b01);
}

// control unit sets Jump AND Jalr for jalr: must give 10, not 01
TEST_F(BranchUnitTestbench, Jalr)
{
    EXPECT_EQ(run(0, 1, 1, 0b000, 5, 6), 0b10);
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
