/*
 *  Verifies the ALU, exits with a 0 on success.
 *
 *  ctrl = {funct7[5], funct3}
 */

#include "base_testbench.h"

Vdut* top;
VerilatedVcdC* tfp;
unsigned int ticks = 0;

// ALU control codes
enum : uint8_t {
    ALU_ADD = 0b0000,
    ALU_SUB = 0b1000,
    ALU_SLL = 0b0001,
    ALU_SLT = 0b0010,
    ALU_SLTU = 0b0011,
    ALU_XOR = 0b0100,
    ALU_SRL = 0b0101,
    ALU_SRA = 0b1101,
    ALU_OR = 0b0110,
    ALU_AND = 0b0111,
};

class ALUTestbench : public BaseTestbench {
   protected:
    void initializeInputs() override {
        top->ctrl = 0;
        top->a = 0;
        top->b = 0;
        // outputs: out, zero, lt, ltu
    }

    // set inputs, evaluate, and check eq on every call
    uint32_t run(uint8_t ctrl, uint32_t a, uint32_t b) {
        top->ctrl = ctrl;
        top->a = a;
        top->b = b;
        top->eval();
        EXPECT_EQ(top->zero, a == b ? 1 : 0)
            << "zero wrong for a=" << a <<  " b=" << b;
        EXPECT_EQ(top->lt, (int32_t)a < (int32_t)b ? 1 : 0)
            << "lt wrong for a=" << a << " b="<< b;
            EXPECT_EQ(top->ltu, a < b ? 1: 0)
            << "ltu wrong for a=" <<a << " b=" << b;
        return top->out;
    }
};

// ---------------- ADD ----------------
TEST_F(ALUTestbench, AddBasic) { EXPECT_EQ(run(ALU_ADD, 1, 2), 3u); }
TEST_F(ALUTestbench, AddOverflowWraps) {
    EXPECT_EQ(run(ALU_ADD, 0xFFFFFFFF, 2), 1u);
}
TEST_F(ALUTestbench, AddNegativeOp) {
    EXPECT_EQ(run(ALU_ADD, 5, 0xFFFFFFFD), 2u);
}  // 5 + (-3)

// ---------------- SUB ----------------
TEST_F(ALUTestbench, SubBasic) { EXPECT_EQ(run(ALU_SUB, 4, 2), 2u); }
TEST_F(ALUTestbench, SubNegResult) {
    EXPECT_EQ(run(ALU_SUB, 1, 2), 0xFFFFFFFFu);
}
TEST_F(ALUTestbench, SubNegOperand) {
    EXPECT_EQ(run(ALU_SUB, 3, 0xFFFFFFFE), 5u);
}  // 3 - (-2)
TEST_F(ALUTestbench, SubEqualSetsEq) { EXPECT_EQ(run(ALU_SUB, 68, 68), 0u); }

// ---------------- LOGIC ----------------
TEST_F(ALUTestbench, Xor) {
    EXPECT_EQ(run(ALU_XOR, 0xF0F0F0F0, 0xFF00FF00), 0x0FF00FF0u);
}
TEST_F(ALUTestbench, XorSelfIsZero) {
    EXPECT_EQ(run(ALU_XOR, 0x12345678, 0x12345678), 0u);
}
TEST_F(ALUTestbench, Or) {
    EXPECT_EQ(run(ALU_OR, 0xF0F0F0F0, 0x0F0F0000), 0xFFFFF0F0u);
}
TEST_F(ALUTestbench, And) {
    EXPECT_EQ(run(ALU_AND, 0xF0F0F0F0, 0xFF00FF00), 0xF000F000u);
}

// ---------------- SLL ----------------
TEST_F(ALUTestbench, SllBasic) { EXPECT_EQ(run(ALU_SLL, 1, 4), 0x10u); }
TEST_F(ALUTestbench, SllMax) { EXPECT_EQ(run(ALU_SLL, 1, 31), 0x80000000u); }
TEST_F(ALUTestbench, SllDropsMsb) {
    EXPECT_EQ(run(ALU_SLL, 0x80000001, 1), 0x2u);
}
TEST_F(ALUTestbench, SllUsesLow5Bits) {
    EXPECT_EQ(run(ALU_SLL, 1, 33), 2u);
}  // 33 & 31 = 1

// ---------------- SRL ----------------
TEST_F(ALUTestbench, SrlZeroFill) {
    EXPECT_EQ(run(ALU_SRL, 0x80000000, 4), 0x08000000u);
}
TEST_F(ALUTestbench, SrlUsesLow5Bits) {
    EXPECT_EQ(run(ALU_SRL, 0x80000000, 0xFFFFFFE4), 0x08000000u);
}

// ---------------- SRA ----------------
TEST_F(ALUTestbench, SraSignFill) {
    EXPECT_EQ(run(ALU_SRA, 0x80000000, 4), 0xF8000000u);
}
TEST_F(ALUTestbench, SraPositive) {
    EXPECT_EQ(run(ALU_SRA, 0x70000000, 4), 0x07000000u);
}
TEST_F(ALUTestbench, SraNeg16By2) {
    EXPECT_EQ(run(ALU_SRA, 0xFFFFFFF0, 2), 0xFFFFFFFCu);
}  // -16 >> 2 = -4
TEST_F(ALUTestbench, SraSraiImmediate) {
    EXPECT_EQ(run(ALU_SRA, 0x80000000, 0x404), 0xF8000000u);
}  // funct7 bit in imm

// ---------------- SLT / SLTU ----------------
struct CmpCase {
    uint32_t a, b, slt, sltu;
};

TEST_F(ALUTestbench, SetLessThan) {
    const CmpCase cases[] = {
        {1, 2, 1, 1},
        {2, 1, 0, 0},
        {5, 5, 0, 0},
        {0xFFFFFFFF, 1, 1, 0},           // -1 < 1 signed, huge unsigned
        {0x80000000, 0x7FFFFFFF, 1, 0},  // INT_MIN vs INT_MAX
        {0, 0xFFFFFFFF, 0, 1},
    };

    for (const auto& c : cases) {
        EXPECT_EQ(run(ALU_SLT, c.a, c.b), c.slt)
            << "slt a=0x" << std::hex << c.a << " b=0x" << c.b;
        EXPECT_EQ(run(ALU_SLTU, c.a, c.b), c.sltu)
            << "sltu a=0x" << std::hex << c.a << " b=0x" << c.b;
    }
}

// ---------------- DEFAULT ----------------
TEST_F(ALUTestbench, UnusedCtrlGivesZero) { EXPECT_EQ(run(0b1001, 5, 3), 0u); }

int main(int argc, char** argv) {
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