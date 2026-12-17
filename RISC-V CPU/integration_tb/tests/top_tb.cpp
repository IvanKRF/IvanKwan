#include <cstdlib>
#include <utility>

#include "performance_testbench.h"

// testbench to evaluate performance of branch predictor

#define CYCLES 10000

TEST_F(PerfTestBench, TestAddiBne) {
    std::cout << "ADDI BNE" << std::endl;
    setupTest("1_addi_bne");
    initSimulation();
    runSimulation(CYCLES, 254);
    EXPECT_EQ(top_->a0, 254);
}

TEST_F(PerfTestBench, TestPdfGaussian) {
    std::cout << "Gaussian" << std::endl;
    setupTest("5_pdf");
    setData("reference/gaussian.mem");
    initSimulation();
    runSimulation(CYCLES * 100, 15363);
    EXPECT_EQ(top_->a0, 15363);
}

TEST_F(PerfTestBench, TestPdfTriangle) {
    std::cout << "Triangle" << std::endl;
    setupTest("5_pdf");
    setData("reference/triangle.mem");
    initSimulation();
    runSimulation(CYCLES * 100, 39404);
    EXPECT_EQ(top_->a0, 39404);
}

TEST_F(PerfTestBench, TestPdfNoisy) {
    std::cout << "Noisy" << std::endl;
    setupTest("5_pdf");
    setData("reference/noisy.mem");
    initSimulation();
    runSimulation(CYCLES * 100, 25513);
    EXPECT_EQ(top_->a0, 25513);
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    auto res = RUN_ALL_TESTS();
    return res;
}
