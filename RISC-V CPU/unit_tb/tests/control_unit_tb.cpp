/*
 *  Verifies the control unit (main decoder + ALU decoder), exits with 0 on success.
 *
 *  Inputs:  opcode, funct3, funct7_5 (instr[30])
 *  Outputs: RegWrite, ResultSrc, MemWrite, ALUctrl, ALUsrcA, ALUsrcB,
 *           ImmSrc, Branch, Jump, Jalr
 *
 *  Branch taken/not-taken is decided in branch_unit.
 *  Outputs an instruction doesn't use are expected to stay at 0.
 */

#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

struct Expected {
    int RegWrite;
    int ResultSrc;
    int MemWrite;
    int ALUctrl;
    int ALUsrcA;
    int ALUsrcB;
    int ImmSrc;
    int Branch;
    int Jump;
    int Jalr;
};

class ControlUnitTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->opcode = 0;
        top->funct3 = 0;
        top->funct7_5 = 0;
    }

    // set inputs, evaluate, compare all 10 outputs against the expected values
    void check(int opcode, int funct3, int funct7_5, Expected e)
    {
        top->opcode = opcode;
        top->funct3 = funct3;
        top->funct7_5 = funct7_5;

        top->eval();

        EXPECT_EQ(top->RegWrite,  e.RegWrite)  << "RegWrite";
        EXPECT_EQ(top->ResultSrc, e.ResultSrc) << "ResultSrc";
        EXPECT_EQ(top->MemWrite,  e.MemWrite)  << "MemWrite";
        EXPECT_EQ(top->ALUctrl,   e.ALUctrl)   << "ALUctrl";
        EXPECT_EQ(top->ALUsrcA,   e.ALUsrcA)   << "ALUsrcA";
        EXPECT_EQ(top->ALUsrcB,   e.ALUsrcB)   << "ALUsrcB";
        EXPECT_EQ(top->ImmSrc,    e.ImmSrc)    << "ImmSrc";
        EXPECT_EQ(top->Branch,    e.Branch)    << "Branch";
        EXPECT_EQ(top->Jump,      e.Jump)      << "Jump";
        EXPECT_EQ(top->Jalr,      e.Jalr)      << "Jalr";
    }
};

// One row per instruction: inputs, then the 10 expected outputs
struct Case {
    const char *name;
    int opcode, funct3, funct7_5;
    Expected e;
};

TEST_F(ControlUnitTestbench, AllInstructions)
{
    const Case cases[] = {
        //  name      opcode     f3     f7_5   RegW Res  MemW ALU     SrcA SrcB Imm    Br J  Jalr
        {"add",       0b0110011, 0b000, 0,    {1,   0b00, 0,  0b0000, 0,   0,   0b000, 0, 0, 0}},
        {"sub",       0b0110011, 0b000, 1,    {1,   0b00, 0,  0b1000, 0,   0,   0b000, 0, 0, 0}},
        {"sra",       0b0110011, 0b101, 1,    {1,   0b00, 0,  0b1101, 0,   0,   0b000, 0, 0, 0}},
        {"addi",      0b0010011, 0b000, 0,    {1,   0b00, 0,  0b0000, 0,   1,   0b000, 0, 0, 0}},
        {"addi -imm", 0b0010011, 0b000, 1,    {1,   0b00, 0,  0b0000, 0,   1,   0b000, 0, 0, 0}},  // instr[30]=1 must not make it sub
        {"srai",      0b0010011, 0b101, 1,    {1,   0b00, 0,  0b1101, 0,   1,   0b000, 0, 0, 0}},
        {"lw",        0b0000011, 0b010, 0,    {1,   0b01, 0,  0b0000, 0,   1,   0b000, 0, 0, 0}},
        {"sw",        0b0100011, 0b010, 0,    {0,   0b00, 1,  0b0000, 0,   1,   0b001, 0, 0, 0}},
        {"bne",       0b1100011, 0b001, 0,    {0,   0b00, 0,  0b1000, 0,   0,   0b010, 1, 0, 0}},
        {"jal",       0b1101111, 0b000, 0,    {1,   0b10, 0,  0b0000, 0,   0,   0b100, 0, 1, 0}},
        {"jalr",      0b1100111, 0b000, 0,    {1,   0b10, 0,  0b0000, 0,   1,   0b000, 0, 1, 1}},
        {"lui",       0b0110111, 0b000, 0,    {1,   0b00, 0,  0b1111, 0,   1,   0b011, 0, 0, 0}},
        {"auipc",     0b0010111, 0b000, 0,    {1,   0b00, 0,  0b0000, 1,   1,   0b011, 0, 0, 0}},
        {"unknown",   0b0000000, 0b000, 0,    {0,   0b00, 0,  0b0000, 0,   0,   0b000, 0, 0, 0}},  // must not write or jump
    };

    for (const auto &c : cases) {
        SCOPED_TRACE(c.name);  // failure message says which instruction
        check(c.opcode, c.funct3, c.funct7_5, c.e);
    }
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
