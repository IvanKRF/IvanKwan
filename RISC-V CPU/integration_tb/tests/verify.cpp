#include <cstdlib>
#include <utility>

#include "cpu_testbench.h"

#define CYCLES 10000

TEST_F(CpuTestbench, TestAddiBne)
{
    setupTest("1_addi_bne");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 254);
}

TEST_F(CpuTestbench, TestLiAdd)
{
    setupTest("2_li_add");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 1000);
}

TEST_F(CpuTestbench, TestLbuSb)
{
    setupTest("3_lbu_sb");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 300);
}

TEST_F(CpuTestbench, TestJalRet)
{
    setupTest("4_jal_ret");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 53);
}

TEST_F(CpuTestbench, TestPdfGaussian)
{
    setupTest("5_pdf");
    setData("reference/gaussian.mem");
    initSimulation();
    runSimulation(CYCLES * 100);
    EXPECT_EQ(top_->a0, 15363);
}

TEST_F(CpuTestbench, TestPdfNoisy)
{
    setupTest("5_pdf");
    setData("reference/noisy.mem");
    initSimulation();
    runSimulation(CYCLES * 100);
    EXPECT_EQ(top_->a0, 25513);
}

TEST_F(CpuTestbench, TestPdfTriangle)
{
    setupTest("5_pdf");
    setData("reference/triangle.mem");
    initSimulation();
    runSimulation(CYCLES * 100);
    EXPECT_EQ(top_->a0, 39404);
}

TEST_F(CpuTestbench, TestAluOps)
{
    setupTest("6_alu_ops");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_-> a0, 205);
}

TEST_F(CpuTestbench, TestBranches)
{
    setupTest("7_branches");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 0x672A);
}

TEST_F(CpuTestbench, TestLoadStore)
{
    setupTest("8_load_store");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 0x8DBE6E2D);
}

TEST_F(CpuTestbench, TestAuipcJalr)
{
    setupTest("9_auipc_jalr");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 0xBFC0100F);
}

TEST_F(CpuTestbench, TestForwarding)
{
    setupTest("10_forwarding");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 667);
}

TEST_F(CpuTestbench, TestLoadStall)
{
    setupTest("11_load_stall");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 124);
}

TEST_F(CpuTestbench, TestFlush)
{
    setupTest("12_flush");
    initSimulation();
    runSimulation(CYCLES);
    EXPECT_EQ(top_->a0, 333);
}

int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    auto res = RUN_ALL_TESTS();
    return res;
}
