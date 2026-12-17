/*
 *  Verifies the sign extension unit, exits with a 0 on success.
 *
 *  imm_src: 000 = I-type, 001 = S-type, 010 = B-type, 011 = U-type, 100 = J-type
 *  Instructions from program.S or assembled with riscv64-unknown-elf-as.
 */

#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class SignExtendTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->instr = 0;
        top->imm_src = 0;
    }

    // set inputs, evaluate, return the extended immediate
    uint32_t run(uint32_t instr, int imm_src)
    {
        top->instr = instr;
        top->imm_src = imm_src;
        top->eval();
        return top->imm_op;
    }
};

TEST_F(SignExtendTestbench, IType)
{
    EXPECT_EQ(run(0x0FF00313, 0b000), 0x000000FFu);  // addi t1, zero, 255
    EXPECT_EQ(run(0xFFF50513, 0b000), 0xFFFFFFFFu);  // addi a0, a0, -1
    EXPECT_EQ(run(0x80000293, 0b000), 0xFFFFF800u);  // addi t0, zero, -2048
}

TEST_F(SignExtendTestbench, SType)
{
    EXPECT_EQ(run(0x00A12223, 0b001), 0x00000004u);  // sw a0, 4(sp)
    EXPECT_EQ(run(0xFE512E23, 0b001), 0xFFFFFFFCu);  // sw t0, -4(sp)
    EXPECT_EQ(run(0x7EA12023, 0b001), 0x000007E0u);  // sw a0, 2016(sp): upper part only
    EXPECT_EQ(run(0x00A12FA3, 0b001), 0x0000001Fu);  // sw a0, 31(sp):   lower part only
}

TEST_F(SignExtendTestbench, BType)
{
    EXPECT_EQ(run(0x00001463, 0b010), 0x00000008u);  // bne zero, zero, +8
    EXPECT_EQ(run(0xFE659CE3, 0b010), 0xFFFFFFF8u);  // bne a1, t1, -8
    EXPECT_EQ(run(0x000010E3, 0b010), 0x00000800u);  // +2048: imm[11] lives in instr[7]
}

TEST_F(SignExtendTestbench, UType)
{
    EXPECT_EQ(run(0x12345537, 0b011), 0x12345000u);  // lui a0, 0x12345
    EXPECT_EQ(run(0xFFFFF2B7, 0b011), 0xFFFFF000u);  // lui t0, 0xFFFFF: low 12 bits stay 0
}

TEST_F(SignExtendTestbench, JType)
{
    EXPECT_EQ(run(0x008000EF, 0b100), 0x00000008u);  // jal ra, +8
    EXPECT_EQ(run(0xFFDFF06F, 0b100), 0xFFFFFFFCu);  // jal x0, -4
    EXPECT_EQ(run(0x001000EF, 0b100), 0x00000800u);  // +0x800: imm[11] lives in instr[20]
    EXPECT_EQ(run(0x000800EF, 0b100), 0x00080000u);  // +0x80000: bit 19 is not the sign bit
    EXPECT_EQ(run(0x800000EF, 0b100), 0xFFF00000u);  // -0x100000: most negative
}

TEST_F(SignExtendTestbench, InvalidImmSrcGivesZero)
{
    EXPECT_EQ(run(0xFFFFFFFF, 0b101), 0u);
    EXPECT_EQ(run(0xFFFFFFFF, 0b111), 0u);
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
