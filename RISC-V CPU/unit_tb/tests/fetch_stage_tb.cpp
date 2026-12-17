#include "base_testbench.h"

Vdut* top;
VerilatedVcdC* tfp;
unsigned int ticks = 0;

class FetchStageTestbench : public BaseTestbench {
   protected:
    void initializeInputs() override {
        top->clk = 0;
        top->rst = 0;
        top->StallF = 0;
        top->PredPCNextF = 0;
        top->PCActualE = 0;
        top->MispredictE = 0;
    }

    void tick() {
        top->clk = 0;
        top->eval();
        top->clk = 1;
        top->eval();
    }

    void reset() {
        top->eval();  // rst = 0 first, so rst going to 1 is an edge
        top->rst = 1;
        top->eval();
        top->rst = 0;
    }
};

TEST_F(FetchStageTestbench, Reset) {
    reset();
    EXPECT_EQ(top->PCF, 0xBFC00000u);
    EXPECT_EQ(top->PCPlus4F, 0xBFC00004u);
}

// predictor says not taken: next PC is PC + 4
TEST_F(FetchStageTestbench, PredictNotTaken) {
    reset();
    top->PredPCNextF = 0xBFC00004;
    tick();
    EXPECT_EQ(top->PCF, 0xBFC00004u);
}

// predictor says taken: fetch follows the predicted target
TEST_F(FetchStageTestbench, PredictTaken) {
    reset();
    top->PredPCNextF = 0xBFC00040;
    tick();
    EXPECT_EQ(top->PCF, 0xBFC00040u);
}

// mispredict in Execute: PCActualE overrides the prediction
TEST_F(FetchStageTestbench, MispredictRedirects) {
    reset();
    top->PredPCNextF = 0xBFC00004;
    top->MispredictE = 1;
    top->PCActualE = 0xBFC00080;
    tick();
    EXPECT_EQ(top->PCF, 0xBFC00080u);
}

TEST_F(FetchStageTestbench, Stall) {
    reset();
    top->PredPCNextF = 0xBFC00004;
    top->StallF = 1;
    tick();
    EXPECT_EQ(top->PCF, 0xBFC00000u);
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