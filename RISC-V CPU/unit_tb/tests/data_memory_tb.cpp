/*
 *  Verifies the data memory, exits with a 0 on success.
 *
 *  funct3 selects the access size and sign:
 *    000 = byte (lb / sb), 001 = half (lh / sh), 010 = word (lw / sw)
 *    100 = byte unsigned (lbu), 101 = half unsigned (lhu)
 */

#include <fstream>

#include "base_testbench.h"

Vdut *top;
VerilatedVcdC *tfp;
unsigned int ticks = 0;

// funct3 codes
enum : uint8_t {
    F3_BYTE = 0b000,  // lb / sb
    F3_HALF = 0b001,  // lh / sh
    F3_WORD = 0b010,  // lw / sw
    F3_BU   = 0b100,  // lbu
    F3_HU   = 0b101,  // lhu
};

class DataMemoryTestbench : public BaseTestbench
{
protected:
    void SetUp() override
    {
        // data.hex is loaded at 0x10000 when the model is built,
        // so create it before BaseTestbench::SetUp() builds the model
        std::ofstream hex("data.hex");
        hex << "AB\nCD\nEF\n12\n";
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
        top->ALUResult = 0;
        top->WriteData = 0;
        top->WriteEnable = 0;
        top->funct3 = F3_WORD;
        // output: ReadData
    }

    void tick()
    {
        top->clk = 0;
        top->eval();
        top->clk = 1;
        top->eval(); // rising edge: writes happen here
    }

    // store: set inputs, one clock edge with WriteEnable high
    void store(uint32_t addr, uint32_t data, uint8_t funct3)
    {
        top->ALUResult = addr;
        top->WriteData = data;
        top->funct3 = funct3;
        top->WriteEnable = 1;
        tick();
        top->WriteEnable = 0;
    }

    // load: asynchronous, no clock needed
    uint32_t load(uint32_t addr, uint8_t funct3)
    {
        top->ALUResult = addr;
        top->funct3 = funct3;
        top->eval();
        return top->ReadData;
    }
};

// data.hex bytes AB CD EF 12 sit at 0x10000..0x10003, little-endian
TEST_F(DataMemoryTestbench, PreloadFromDataHex)
{
    EXPECT_EQ(load(0x10000, F3_WORD), 0x12EFCDABu);
    EXPECT_EQ(load(0x10001, F3_BU), 0xCDu);
}

// word
TEST_F(DataMemoryTestbench, SwLwRoundTrip)
{
    store(0x100, 0xDEADBEEF, F3_WORD);
    EXPECT_EQ(load(0x100, F3_WORD), 0xDEADBEEFu);
}

TEST_F(DataMemoryTestbench, LittleEndianByteOrder)
{
    store(0x100, 0x11223344, F3_WORD);
    EXPECT_EQ(load(0x100, F3_BU), 0x44u); // lowest address = lowest byte
    EXPECT_EQ(load(0x101, F3_BU), 0x33u);
    EXPECT_EQ(load(0x102, F3_BU), 0x22u);
    EXPECT_EQ(load(0x103, F3_BU), 0x11u);
}

// store sizes
TEST_F(DataMemoryTestbench, SbWritesOneByteOnly)
{
    store(0x200, 0xAABBCCDD, F3_WORD);
    store(0x201, 0xFFFFFF11, F3_BYTE); // upper bits of WriteData must be ignored
    EXPECT_EQ(load(0x200, F3_WORD), 0xAABB11DDu);
}

TEST_F(DataMemoryTestbench, ShWritesTwoBytesOnly)
{
    store(0x200, 0xAABBCCDD, F3_WORD);
    store(0x202, 0xFFFF1234, F3_HALF);
    EXPECT_EQ(load(0x200, F3_WORD), 0x1234CCDDu);
}

// load sign / zero extension
TEST_F(DataMemoryTestbench, LbSignExtendsNegative)
{
    store(0x300, 0x80, F3_BYTE);
    EXPECT_EQ(load(0x300, F3_BYTE), 0xFFFFFF80u); // lb:  -128
    EXPECT_EQ(load(0x300, F3_BU), 0x00000080u);   // lbu: 128
}

TEST_F(DataMemoryTestbench, LbPositiveUnchanged)
{
    store(0x300, 0x7F, F3_BYTE);
    EXPECT_EQ(load(0x300, F3_BYTE), 0x7Fu);
}

TEST_F(DataMemoryTestbench, LhSignExtendsNegative)
{
    store(0x300, 0x8001, F3_HALF);
    EXPECT_EQ(load(0x300, F3_HALF), 0xFFFF8001u); // lh
    EXPECT_EQ(load(0x300, F3_HU), 0x00008001u);   // lhu
}

// write control
TEST_F(DataMemoryTestbench, NoWriteWhenDisabled)
{
    store(0x400, 0x12345678, F3_WORD);

    top->ALUResult = 0x400;
    top->WriteData = 0xFFFFFFFF;
    top->funct3 = F3_WORD;
    top->WriteEnable = 0;
    tick();

    EXPECT_EQ(load(0x400, F3_WORD), 0x12345678u);
}

TEST_F(DataMemoryTestbench, WriteOnlyOnClockEdge)
{
    store(0x400, 0x12345678, F3_WORD);

    top->ALUResult = 0x400;
    top->WriteData = 0xCAFEF00D;
    top->funct3 = F3_WORD;
    top->WriteEnable = 1;
    top->clk = 0;
    top->eval(); // inputs change, but no rising edge yet
    EXPECT_EQ(top->ReadData, 0x12345678u);

    top->clk = 1;
    top->eval(); // rising edge
    EXPECT_EQ(top->ReadData, 0xCAFEF00Du);
}

TEST_F(DataMemoryTestbench, LoadOnlyFunct3DoesNotWrite)
{
    store(0x400, 0x12345678, F3_WORD);
    store(0x400, 0xFFFFFFFF, F3_BU); // funct3 = 100 has no store
    EXPECT_EQ(load(0x400, F3_WORD), 0x12345678u);
}

// program 3_lbu_sb.s
TEST_F(DataMemoryTestbench, LbuSbProgram)
{
    store(0x10000, 100, F3_BYTE);
    store(0x10001, 200, F3_BYTE);
    uint32_t t3 = load(0x10000, F3_BU);
    uint32_t t4 = load(0x10001, F3_BU);
    EXPECT_EQ(t3, 100u);
    EXPECT_EQ(t4, 200u);
    EXPECT_EQ(t3 + t4, 300u);
}

int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}