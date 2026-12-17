
#include "base_testbench.h"

Vdut* top;
VerilatedVcdC* tfp;
unsigned int ticks = 0;

class HazardUnitTestbench : public BaseTestbench {
   protected:
    void initializeInputs() override {
        top->Rs1D = 0;
        top->Rs2D = 0;
        top->Rs1E = 0;
        top->Rs2E = 0;
        top->RdE = 0;
        top->RdM = 0;
        top->RdW = 0;
        top->RegWriteM = 0;
        top->RegWriteW = 0;
        top->MispredictE = 0;
        top->ResultSrcE_0 = 0;
    }


    // sources of the instruction currently in Execute
    void execSources(int rs1, int rs2) {
        top->Rs1E = rs1;
        top->Rs2E = rs2;
    }

    // instruction in Memory stage writing rd
    void memWrites(int rd, int regWrite = 1) {
        top->RdM = rd;
        top->RegWriteM = regWrite;
    }

    // instruction in Writeback stage writing rd
    void wbWrites(int rd, int regWrite = 1) {
        top->RdW = rd;
        top->RegWriteW = regWrite;
    }

    // instruction in Execute with destination rd (isLoad = lw in Execute)
    void execDest(int rd, int isLoad) {
        top->RdE = rd;
        top->ResultSrcE_0 = isLoad;
    }

    // sources of the instruction currently in Decode
    void decodeSources(int rs1, int rs2) {
        top->Rs1D = rs1;
        top->Rs2D = rs2;
    }

    void expectNoStallOrFlush() {
        EXPECT_EQ(top->StallF, 0);
        EXPECT_EQ(top->StallD, 0);
        EXPECT_EQ(top->FlushD, 0);
        EXPECT_EQ(top->FlushE, 0);
    }
};

// ===================== Forwarding =====================

TEST_F(HazardUnitTestbench, IdleNoHazards) {
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
    EXPECT_EQ(top->ForwardBE, 0b00);
    expectNoStallOrFlush();
}

TEST_F(HazardUnitTestbench, NoMatchNoForward) {
    execSources(5, 6);
    memWrites(7);
    wbWrites(8);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
    EXPECT_EQ(top->ForwardBE, 0b00);
}

TEST_F(HazardUnitTestbench, ForwardA_FromMemory) {
    execSources(5, 6);
    memWrites(5);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b10);
    EXPECT_EQ(top->ForwardBE, 0b00);
}

TEST_F(HazardUnitTestbench, ForwardA_FromWriteback) {
    execSources(5, 6);
    wbWrites(5);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b01);
    EXPECT_EQ(top->ForwardBE, 0b00);
}

TEST_F(HazardUnitTestbench, ForwardB_FromMemory) {
    execSources(5, 6);
    memWrites(6);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
    EXPECT_EQ(top->ForwardBE, 0b10);
}

TEST_F(HazardUnitTestbench, ForwardB_FromWriteback) {
    execSources(5, 6);
    wbWrites(6);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
    EXPECT_EQ(top->ForwardBE, 0b01);
}

// both M and W write the same register: M is the newer value and must win
TEST_F(HazardUnitTestbench, MemoryHasPriorityOverWriteback) {
    execSources(5, 5);
    memWrites(5);
    wbWrites(5);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b10);
    EXPECT_EQ(top->ForwardBE, 0b10);
}

// A from M, B from W at the same time
TEST_F(HazardUnitTestbench, ForwardBothOperandsDifferentStages) {
    execSources(5, 6);
    memWrites(5);
    wbWrites(6);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b10);
    EXPECT_EQ(top->ForwardBE, 0b01);
}

// register matches but the instruction doesn't write (e.g. sw / branch)
TEST_F(HazardUnitTestbench, NoForwardWithoutRegWrite) {
    execSources(5, 6);
    memWrites(5, 0);
    wbWrites(6, 0);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
    EXPECT_EQ(top->ForwardBE, 0b00);
}

// x0 is hardwired to 0, never forward it.
// Other operand is non-zero on purpose: catches checking the wrong rs for != 0.
TEST_F(HazardUnitTestbench, NeverForwardX0_OperandA) {
    execSources(0, 6);
    memWrites(0);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);

    wbWrites(0);
    memWrites(7);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b00);
}

TEST_F(HazardUnitTestbench, NeverForwardX0_OperandB) {
    execSources(6, 0);
    memWrites(0);
    top->eval();
    EXPECT_EQ(top->ForwardBE, 0b00);

    wbWrites(0);
    memWrites(7);
    top->eval();
    EXPECT_EQ(top->ForwardBE, 0b00);
}

// forwarding alone must never stall or flush
TEST_F(HazardUnitTestbench, ForwardingDoesNotStall) {
    execSources(5, 6);
    memWrites(5);
    wbWrites(6);
    top->eval();
    expectNoStallOrFlush();
}

// ===================== Load-use stall =====================

TEST_F(HazardUnitTestbench, LoadUseStall_Rs1) {
    execDest(5, 1);
    decodeSources(5, 6);
    top->eval();
    EXPECT_EQ(top->StallF, 1);
    EXPECT_EQ(top->StallD, 1);
    EXPECT_EQ(top->FlushE, 1);
    EXPECT_EQ(top->FlushD, 0);
}

TEST_F(HazardUnitTestbench, LoadUseStall_Rs2) {
    execDest(6, 1);
    decodeSources(5, 6);
    top->eval();
    EXPECT_EQ(top->StallF, 1);
    EXPECT_EQ(top->StallD, 1);
    EXPECT_EQ(top->FlushE, 1);
    EXPECT_EQ(top->FlushD, 0);
}

TEST_F(HazardUnitTestbench, LoadNoDependencyNoStall) {
    execDest(7, 1);
    decodeSources(5, 6);
    top->eval();
    expectNoStallOrFlush();
}

// dependency on a non-load in Execute: forwarding handles it, no stall
TEST_F(HazardUnitTestbench, NonLoadDependencyNoStall) {
    execDest(5, 0);
    decodeSources(5, 6);
    top->eval();
    expectNoStallOrFlush();
}

// ===================== Control hazard =====================

TEST_F(HazardUnitTestbench, MispredictFlushes) {
    top->MispredictE = 1;
    top->eval();
    EXPECT_EQ(top->FlushD, 1);
    EXPECT_EQ(top->FlushE, 1);
    EXPECT_EQ(top->StallF, 0);
    EXPECT_EQ(top->StallD, 0);
}

TEST_F(HazardUnitTestbench, CorrectPredictionNoFlush) {
    top->MispredictE = 0;
    decodeSources(5, 6);
    execSources(5, 6);
    top->eval();
    expectNoStallOrFlush();
}

// forwarding still works while a mispredicted branch is in Execute
// (the branch itself may need forwarded operands to compare)
TEST_F(HazardUnitTestbench, MispredictStillForwards) {
    top->MispredictE = 1;
    execSources(5, 6);
    memWrites(5);
    wbWrites(6);
    top->eval();
    EXPECT_EQ(top->ForwardAE, 0b10);
    EXPECT_EQ(top->ForwardBE, 0b01);
    EXPECT_EQ(top->FlushD, 1);
    EXPECT_EQ(top->FlushE, 1);
}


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