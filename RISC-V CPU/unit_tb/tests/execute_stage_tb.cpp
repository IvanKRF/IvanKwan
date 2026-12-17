#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

class ExecuteStageTestbench : public BaseTestbench
{
protected:
    void initializeInputs() override
    {
        top->SrcAE = 0;
        top->WriteDataE = 0;
        top->PCE = 0xBFC00020;
        top->ImmExtE = 0;
        top->ALUControlE = 0;
        top->ALUSrcAE = 0;
        top->ALUSrcBE = 0;
        top->BranchE = 0;
        top->JumpE = 0;
        top->JalrE = 0;
        top->funct3E = 0;
    }
};

TEST_F(ExecuteStageTestbench, Add)
{
    top->SrcAE = 5;
    top->WriteDataE = 7;
    top->eval();
    EXPECT_EQ(top->ALUResultE, 12u);
    EXPECT_EQ(top->PCSrcE, 0);
}

// beq with equal values: taken, target = PC + imm
TEST_F(ExecuteStageTestbench, BeqTaken)
{
    top->BranchE = 1;
    top->ALUControlE = 0b1000;
    top->SrcAE = 9;
    top->WriteDataE = 9;
    top->ImmExtE = 8;
    top->eval();
    EXPECT_EQ(top->PCSrcE, 1);
    EXPECT_EQ(top->PCTargetE, 0xBFC00028u);
}

TEST_F(ExecuteStageTestbench, Jal)
{
    top->JumpE = 1;
    top->ImmExtE = 16;
    top->eval();
    EXPECT_EQ(top->PCSrcE, 1);
    EXPECT_EQ(top->PCTargetE, 0xBFC00030u);
}

// jalr: target = rs1 + imm, not PC + imm
TEST_F(ExecuteStageTestbench, Jalr)
{
    top->JumpE = 1;
    top->JalrE = 1;
    top->SrcAE = 0xBFC00100;
    top->ImmExtE = 4;
    top->eval();
    EXPECT_EQ(top->PCSrcE, 2);
    EXPECT_EQ(top->PCTargetE, 0xBFC00104u);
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
