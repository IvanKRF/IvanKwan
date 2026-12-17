/*
 *  Verifies the block-based main memory, exits with a 0 on success.
 *
 *  One block = 16 bytes = 128 bits. Verilator stores a 128-bit port as an
 *  array of four 32-bit words: rdata[0] = bytes 0-3, ..., rdata[3] = bytes 12-15.
 */

#include <array>
#include <fstream>

#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

using Block = std::array<uint32_t, 4>;  // word 0 = lowest address

class MainMemoryTestbench : public BaseTestbench
{
protected:
    void SetUp() override
    {
        // data.hex is loaded at 0x10000 when the model is built,
        // so create it before BaseTestbench::SetUp() builds the model.
        // 32 bytes: 00 01 02 ... 1F (two blocks)
        std::ofstream hex("data.hex");
        for (int i = 0; i < 32; i++)
            hex << std::hex << i << "\n";
        hex.close();

        BaseTestbench::SetUp();
    }

    void TearDown() override
    {
        BaseTestbench::TearDown();
        std::remove("data.hex");
    }

    void initializeInputs() override
    {
        top->clk = 0;
        top->raddr = 0;
        top->waddr = 0;
        top->we = 0;
        for (int i = 0; i < 4; i++)
            top->wdata[i] = 0;
        // output: rdata
    }

    void tick()
    {
        top->clk = 0;
        top->eval();
        top->clk = 1;
        top->eval(); // rising edge: writes happen here
    }

    // write a whole block: one clock edge with we high
    void writeBlock(uint32_t addr, const Block &b)
    {
        top->waddr = addr;
        for (int i = 0; i < 4; i++)
            top->wdata[i] = b[i];
        top->we = 1;
        tick();
        top->we = 0;
    }

    // read a whole block: asynchronous, no clock needed
    Block readBlock(uint32_t addr)
    {
        top->raddr = addr;
        top->eval();
        return {top->rdata[0], top->rdata[1], top->rdata[2], top->rdata[3]};
    }

    void expectBlock(const Block &got, const Block &want)
    {
        for (int i = 0; i < 4; i++)
            EXPECT_EQ(got[i], want[i]) << "word " << i;
    }
};

// Preload
// data.hex bytes 00..0F land at 0x10000..0x1000F, little-endian
TEST_F(MainMemoryTestbench, PreloadFromDataHex)
{
    expectBlock(readBlock(0x10000),
                {0x03020100, 0x07060504, 0x0B0A0908, 0x0F0E0D0C});
}

TEST_F(MainMemoryTestbench, PreloadSecondBlock)
{
    expectBlock(readBlock(0x10010),
                {0x13121110, 0x17161514, 0x1B1A1918, 0x1F1E1D1C});
}
// Write / read
TEST_F(MainMemoryTestbench, WriteThenReadBack)
{
    Block b = {0x11111111, 0x22222222, 0x33333333, 0x44444444};
    writeBlock(0x200, b);
    expectBlock(readBlock(0x200), b);
}

TEST_F(MainMemoryTestbench, WriteDoesNotTouchNeighbours)
{
    Block next = {0xAAAAAAAA, 0xBBBBBBBB, 0xCCCCCCCC, 0xDDDDDDDD};
    Block prev = {0x01010101, 0x02020202, 0x03030303, 0x04040404};
    writeBlock(0x210, next);
    writeBlock(0x1F0, prev);
    writeBlock(0x200, {0xDEADBEEF, 0xCAFEF00D, 0x12345678, 0x9ABCDEF0});

    expectBlock(readBlock(0x210), next); // block after is unchanged
    expectBlock(readBlock(0x1F0), prev); // block before is unchanged
}

// Write control
TEST_F(MainMemoryTestbench, NoWriteWhenDisabled)
{
    Block b = {0x11111111, 0x22222222, 0x33333333, 0x44444444};
    writeBlock(0x300, b);

    top->waddr = 0x300;
    for (int i = 0; i < 4; i++)
        top->wdata[i] = 0xFFFFFFFF;
    top->we = 0;
    tick();

    expectBlock(readBlock(0x300), b);
}

TEST_F(MainMemoryTestbench, WriteOnlyOnClockEdge)
{
    Block oldB = {0x11111111, 0x22222222, 0x33333333, 0x44444444};
    Block newB = {0x55555555, 0x66666666, 0x77777777, 0x88888888};
    writeBlock(0x300, oldB);

    top->raddr = 0x300;
    top->waddr = 0x300;
    for (int i = 0; i < 4; i++)
        top->wdata[i] = newB[i];
    top->we = 1;
    top->clk = 0;
    top->eval(); // inputs change, but no rising edge yet
    expectBlock({top->rdata[0], top->rdata[1], top->rdata[2], top->rdata[3]}, oldB);

    top->clk = 1;
    top->eval(); // rising edge
    expectBlock({top->rdata[0], top->rdata[1], top->rdata[2], top->rdata[3]}, newB);
}

// Cache miss with dirty victim
// In one cycle the cache reads the new block and writes back the old one,
// at different addresses. The read must not be affected by the write.
TEST_F(MainMemoryTestbench, ReadAndWriteSameCycle)
{
    Block victim = {0xD1D1D1D1, 0xD2D2D2D2, 0xD3D3D3D3, 0xD4D4D4D4};

    top->raddr = 0x10000; // new block (preloaded 00..0F)
    top->waddr = 0x400;   // where the dirty victim goes
    for (int i = 0; i < 4; i++)
        top->wdata[i] = victim[i];
    top->we = 1;
    top->clk = 0;
    top->eval();
    expectBlock({top->rdata[0], top->rdata[1], top->rdata[2], top->rdata[3]},
                {0x03020100, 0x07060504, 0x0B0A0908, 0x0F0E0D0C});

    top->clk = 1;
    top->eval(); // victim written at the edge
    top->we = 0;

    expectBlock(readBlock(0x400), victim);
    expectBlock(readBlock(0x10000),
                {0x03020100, 0x07060504, 0x0B0A0908, 0x0F0E0D0C});
}

int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}