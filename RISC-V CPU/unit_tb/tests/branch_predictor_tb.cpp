
#include "base_testbench.h"

Vdut* top;
VerilatedVcdC* tfp;
unsigned int ticks = 0;

static const uint32_t BUFFER_SIZE = 256;
static const uint32_t ALIAS_STRIDE =
    BUFFER_SIZE * 4;  // same index, different tag

static const uint32_t BR_A = 0xBFC00010;
static const uint32_t TGT_A = 0xBFC00100;
static const uint32_t BR_B = 0xBFC00020;
static const uint32_t TGT_B = 0xBFC00200;

class BranchPredictorTestbench : public BaseTestbench {
   protected:
    void initializeInputs() override {
        top->clk = 0;
        top->rst = 0;
        top->PCF = 0;
        top->BranchE = 0;
        top->JumpE = 0;
        top->JalrE = 0;

        top->PCE = 0;
        top->PCTargetE = 0;
        top->PCSrcE = 0;
        // outputs: predict_taken, pred_target
        reset();
    }

    void tick() {
        top->clk = 0;
        top->eval();
        top->clk = 1;
        top->eval();  // rising edge: BTB write happens here
    }

    void reset() {
        top->rst = 1;
        tick();
        top->rst = 0;
        top->eval();
    }

    // one branch resolving in the execute stage
    void update_branch(uint32_t branch_pc, bool taken, uint32_t target) {
        top->PCE = branch_pc;
        top->BranchE = 1;
        top->JumpE = 0;
        top->PCSrcE = taken ? 0b01 : 0b00;
        top->PCTargetE = target;
        tick();
        top->BranchE = 0;
        top->PCSrcE = 0;
        top->eval();
    }

    // one branch resolving in the execute stage
    void update_jump(uint32_t branch_pc, bool taken, uint32_t target) {
        top->PCE = branch_pc;
        top->BranchE = 0;
        top->JumpE = 1;
        top->PCSrcE = taken ? 0b10 : 0b00;
        top->PCTargetE = target;
        tick();
        top->JumpE = 0;
        top->PCSrcE = 0;
        top->eval();
    }

    // one branch resolving in the execute stage
    void update_jalr(uint32_t branch_pc, bool taken, uint32_t target) {
        top->PCE = branch_pc;
        top->JumpE = 1;
        top->JalrE = 1;
        top->PCSrcE = taken ? 0b10 : 0b00;
        top->PCTargetE = target;
        tick();
        top->JalrE = 0;
        top->JumpE = 0;
        top->PCSrcE = 0;
        top->eval();
    }

    // fetch-stage lookup (combinational, no clock)
    bool predict(uint32_t fetch_pc) {
        top->PCF = fetch_pc;
        top->eval();
        return top->PredPCNextF != fetch_pc + 4; 
    }
};

// after reset nothing should be predicted taken
TEST_F(BranchPredictorTestbench, EmptyAfterReset) {
    EXPECT_FALSE(predict(BR_A));
    EXPECT_FALSE(predict(BR_B));
    EXPECT_FALSE(predict(0xBFC00000));
}

// a taken branch gets allocated and is predicted taken with the right target
TEST_F(BranchPredictorTestbench, AllocateOnTaken) {
    update_branch(BR_A, true, TGT_A);

    EXPECT_TRUE(predict(BR_A));
    EXPECT_EQ(top->PredPCNextF, TGT_A);
}

// a not-taken branch that misses should not be allocated
TEST_F(BranchPredictorTestbench, NoAllocateOnNotTaken) {
    update_branch(BR_A, false, TGT_A);

    EXPECT_FALSE(predict(BR_A));

    // a later taken update should still allocate it as a fresh entry
    update_branch(BR_A, true, TGT_A);
    EXPECT_TRUE(predict(BR_A));
}


// prediction depends only on pc, no clock edge needed
TEST_F(BranchPredictorTestbench, PredictionIsCombinational) {
    update_branch(BR_A, true, TGT_A);

    top->PCF = BR_A;
    top->eval();
    EXPECT_EQ(top->PredPCNextF, TGT_A);

    top->PCF = BR_B;  // change pc without ticking
    top->eval();
    EXPECT_EQ(top->PredPCNextF, BR_B + 4);
}

// Weakly Taken --not taken--> Weakly Not Taken: one not-taken flips a fresh entry's prediction
TEST_F(BranchPredictorTestbench, WeaklyTakenToWeaklyNotTaken) {
    update_branch(BR_A, true, TGT_A);   // WT
    update_branch(BR_A, false, TGT_A);  // WNT

    EXPECT_FALSE(predict(BR_A));

    update_branch(BR_A, true, TGT_A);  // back to WT
    EXPECT_TRUE(predict(BR_A));
}

// Strongly Taken: one not-taken (e.g. a loop exit) should NOT flip the prediction
TEST_F(BranchPredictorTestbench, StronglyTakenHysteresis) {
    for (int i = 0; i < 5; i++)
        update_branch(BR_A, true, TGT_A);  // saturate at ST

    update_branch(BR_A, false, TGT_A);  // ST -> WT
    EXPECT_TRUE(predict(BR_A));

    update_branch(BR_A, false, TGT_A);  // WT -> WNT
    EXPECT_FALSE(predict(BR_A));
}

// Strongly Not Taken: one taken should NOT flip the prediction
TEST_F(BranchPredictorTestbench, StronglyNotTakenHysteresis) {
    update_branch(BR_A, true, TGT_A);                        // allocate (WT)
    for (int i = 0; i < 5; i++)
        update_branch(BR_A, false, TGT_A);  // saturate at SNT

    update_branch(BR_A, true, TGT_A);  // SNT -> WNT
    EXPECT_FALSE(predict(BR_A));

    update_branch(BR_A, true, TGT_A);  // WNT -> WT
    EXPECT_TRUE(predict(BR_A));
}


// two branches at different indices don't affect each other
TEST_F(BranchPredictorTestbench, IndependentEntries) {
    update_branch(BR_A, true, TGT_A);
    update_branch(BR_B, true, TGT_B);

    EXPECT_TRUE(predict(BR_A));
    EXPECT_EQ(top->PredPCNextF, TGT_A);
    EXPECT_TRUE(predict(BR_B));
    EXPECT_EQ(top->PredPCNextF, TGT_B);

    update_branch(BR_B, false, TGT_B);  // only B moves to WNT
    EXPECT_TRUE(predict(BR_A));
    EXPECT_FALSE(predict(BR_B));
}

// same index, different tag: must miss, and allocating replaces the old entry
TEST_F(BranchPredictorTestbench, TagMismatchAndEviction) {
    const uint32_t alias = BR_A + ALIAS_STRIDE;
    const uint32_t alias_tgt = 0xBFC00300;

    update_branch(BR_A, true, TGT_A);
    EXPECT_FALSE(predict(alias)) << "same index but different tag must miss";

    update_branch(alias, true, alias_tgt);  // evicts BR_A
    EXPECT_TRUE(predict(alias));
    EXPECT_EQ(top->PredPCNextF, alias_tgt);
    EXPECT_FALSE(predict(BR_A)) << "old entry should have been replaced";
}

// first and last index both work (catches off-by-one array sizes / index
// slices)
TEST_F(BranchPredictorTestbench, IndexBoundaries) {
    const uint32_t first = 0xBFC00000;  // index 0
    const uint32_t last =
        0xBFC00000 + (BUFFER_SIZE - 1) * 4;  // index BUFFER_SIZE-1

    update_branch(first, true, 0xBFC00400);
    update_branch(last, true, 0xBFC00800);

    EXPECT_TRUE(predict(first));
    EXPECT_EQ(top->PredPCNextF, 0xBFC00400);
    EXPECT_TRUE(predict(last));
    EXPECT_EQ(top->PredPCNextF, 0xBFC00800);
}

// fetch reading the entry being written this cycle sees the old value until the
// edge
TEST_F(BranchPredictorTestbench, ReadDuringWrite) {
    top->PCF = BR_A;
    top->BranchE = 1;
    top->PCE = BR_A;
    top->PCSrcE = 0b01;
    top->PCTargetE = TGT_A;
    top->clk = 0;
    top->eval();
    EXPECT_FALSE(predict(BR_A))
        << "write should not be visible before the clock edge";

    top->clk = 1;
    top->eval();
    top->BranchE = 0;
    top->eval();
    EXPECT_TRUE(predict(BR_A));
}

// reset clears entries that were already allocated
TEST_F(BranchPredictorTestbench, ResetClearsEntries) {
    update_branch(BR_A, true, TGT_A);
    update_branch(BR_B, true, TGT_B);
    ASSERT_TRUE(predict(BR_A));

    reset();

    EXPECT_FALSE(predict(BR_A));
    EXPECT_FALSE(predict(BR_B));
}

// check that branch predictor applies to JAL
TEST_F(BranchPredictorTestbench, JALAllocatedandPrecited) {
    update_jump(BR_A, true, TGT_A);
    EXPECT_TRUE(predict(BR_A));
}

// JALR is ignored
TEST_F(BranchPredictorTestbench, JALRIgnored) {
    update_jalr(BR_A, true, TGT_A);
    EXPECT_FALSE(predict(BR_A));
}

// JALR doesn't evict existing entry
TEST_F(BranchPredictorTestbench, JALRnoEvict) {
    update_branch(BR_A, true, TGT_A);
    update_jalr(BR_A + ALIAS_STRIDE, true, TGT_B);
    EXPECT_TRUE(predict(BR_A));
}

// target gets updated
TEST_F(BranchPredictorTestbench, TargetUpdated) {
    update_branch(BR_A, true, TGT_A);
    update_branch(BR_A, true, TGT_B);
    predict(BR_A);

    EXPECT_EQ(top->PredPCNextF, TGT_B);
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