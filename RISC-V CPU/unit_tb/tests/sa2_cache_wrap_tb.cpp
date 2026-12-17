/*
 *  Verifies the 2-way cache (sa2_cache) together with main_memory,
 *  through the sa2_cache_wrap test wrapper. Exits with a 0 on success.
 *
 *  Cache: 8 sets x 2 ways x 16-byte blocks, write-back, write-allocate.
 *  Address: | tag [16:7] | set [6:4] | offset [3:0] |
 *  Two addresses 0x80 (128) bytes apart map to the same set.
 *
 *  data.hex preloads 0x10000..0x1001F with the bytes 00 01 02 ... 1F.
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

// what the cache did during one access (sampled before the clock edge)
struct Access {
    uint32_t data;     // ReadData
    bool hit;          // hit
    bool wb;           // a dirty block was written back
    uint32_t wb_addr;  // where it was written back to
};

class Sa2CacheTestbench : public BaseTestbench
{
protected:
    int hits = 0;
    int misses = 0;
    int writebacks = 0;

    void SetUp() override
    {
        // main_memory loads data.hex at 0x10000 when the model is built,
        // so create it before BaseTestbench::SetUp() builds the model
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
        top->addr = 0;
        top->WriteData = 0;
        top->MemWrite = 0;
        top->MemRead = 0;
        top->funct3 = F3_WORD;
        // outputs: ReadData, hit, wb, wb_addr
    }

    // one memory access = one clock cycle, like one load/store instruction
    Access access(uint32_t addr, uint8_t funct3, bool write, uint32_t wdata = 0)
    {
        top->addr = addr;
        top->funct3 = funct3;
        top->MemRead = !write;
        top->MemWrite = write;
        top->WriteData = wdata;

        top->clk = 0;
        top->eval();  // combinational outputs settle (async read)
        Access a = {top->ReadData, (bool)top->hit, (bool)top->wb, top->wb_addr};

        top->clk = 1;
        top->eval();  // rising edge: cache line and main memory update

        top->MemRead = 0;
        top->MemWrite = 0;

        a.hit ? hits++ : misses++;
        if (a.wb) writebacks++;
        return a;
    }

    Access load(uint32_t addr, uint8_t funct3 = F3_WORD) { return access(addr, funct3, false); }
    Access store(uint32_t addr, uint32_t data, uint8_t funct3 = F3_WORD) { return access(addr, funct3, true, data); }
};

// hit / miss

// first access to a block misses, but still returns the right data
TEST_F(Sa2CacheTestbench, LoadMissThenHit)
{
    Access a = load(0x10000);
    EXPECT_FALSE(a.hit);
    EXPECT_EQ(a.data, 0x03020100u);

    Access b = load(0x10000);
    EXPECT_TRUE(b.hit);
    EXPECT_EQ(b.data, 0x03020100u);
}

// spatial locality: the rest of the 16-byte block hits, the next block misses
TEST_F(Sa2CacheTestbench, WholeBlockIsFetched)
{
    EXPECT_FALSE(load(0x10000, F3_BU).hit);
    for (uint32_t i = 1; i < 16; i++) {
        Access a = load(0x10000 + i, F3_BU);
        EXPECT_TRUE(a.hit) << "offset " << i;
        EXPECT_EQ(a.data, i) << "offset " << i;
    }
    EXPECT_FALSE(load(0x10010, F3_BU).hit);  // next block
}

// textbook Example 8.9: loop of 3 loads x 5 iterations within one block
// -> 1 miss out of 15
TEST_F(Sa2CacheTestbench, Example8_9_SpatialLocality)
{
    for (int i = 0; i < 5; i++) {
        load(0x10004);
        load(0x1000C);
        load(0x10008);
    }
    EXPECT_EQ(misses, 1);
    EXPECT_EQ(hits, 14);
}

// textbook Example 8.8: two addresses that conflicted in the direct-mapped 
// cache now fit in the two ways of one set -> only the first 2 accesses miss
TEST_F(Sa2CacheTestbench, Example8_8_NoConflictWithTwoWays)
{
    for (int i = 0; i < 5; i++) {
        load(0x10004);   // set 0
        load(0x10084);   // set 0, 128 bytes later
    }
    EXPECT_EQ(misses, 2);// direct mapped: 10
    EXPECT_EQ(hits, 8);
}

// no load/store -> nothing is allocated
TEST_F(Sa2CacheTestbench, NoAccessNoAllocate)
{
    top->addr = 0x10000;
    top->MemRead = 0;
    top->MemWrite = 0;
    top->clk = 0;
    top->eval();
    top->clk = 1;
    top->eval();

    EXPECT_FALSE(load(0x10000).hit);
}

// load sizes

TEST_F(Sa2CacheTestbench, LoadSizesAndSign)
{
    store(0x10020, 0x8001FF80);                       // bytes: 80 FF 01 80
    EXPECT_EQ(load(0x10020, F3_BYTE).data, 0xFFFFFF80u);  // lb  -128
    EXPECT_EQ(load(0x10020, F3_BU).data,   0x00000080u);  // lbu  128
    EXPECT_EQ(load(0x10020, F3_HALF).data, 0xFFFFFF80u);  // lh  0xFF80
    EXPECT_EQ(load(0x10020, F3_HU).data,   0x0000FF80u);  // lhu
    EXPECT_EQ(load(0x10022, F3_HALF).data, 0xFFFF8001u);  // lh  0x8001
    EXPECT_EQ(load(0x10022, F3_HU).data,   0x00008001u);  // lhu
    EXPECT_EQ(load(0x10020, F3_WORD).data, 0x8001FF80u);  // lw
}

// stores

// store hit: only the stored byte changes, the rest of the line is kept
TEST_F(Sa2CacheTestbench, StoreHitMergesByte)
{
    load(0x10000);                                 // bring the block in
    EXPECT_TRUE(store(0x10001, 0xFFFFFFAA, F3_BYTE).hit);
    EXPECT_EQ(load(0x10000).data, 0x0302AA00u);    // only byte 1 changed
}

TEST_F(Sa2CacheTestbench, StoreHalfAndWord)
{
    load(0x10000);
    store(0x10004, 0xFFFF1234, F3_HALF);           // sh: bytes 4-5
    store(0x10008, 0xDEADBEEF, F3_WORD);           // sw: bytes 8-11
    EXPECT_EQ(load(0x10004).data, 0x07061234u);    // bytes 6-7 unchanged
    EXPECT_EQ(load(0x10008).data, 0xDEADBEEFu);
    EXPECT_EQ(load(0x1000C).data, 0x0F0E0D0Cu);    // next word unchanged
}

// write-allocate: a store miss fetches the block, then writes into it
TEST_F(Sa2CacheTestbench, StoreMissWriteAllocate)
{
    Access s = store(0x10012, 0xAA, F3_BYTE);      // block 0x10010 not cached
    EXPECT_FALSE(s.hit);

    Access a = load(0x10010);                      // now cached
    EXPECT_TRUE(a.hit);
    EXPECT_EQ(a.data, 0x13AA1110u);                // fetched neighbours + stored byte
}

// write-back

/*  evicting a dirty line writes it back to its OLD address,
    and the stored value survives in main memory
    use three blocks in set 0: A = 0x10000, B = 0x10080, C = 0x10100 */ 
TEST_F(Sa2CacheTestbench, DirtyLineWrittenBackOnEviction)
{
    store(0x10000, 0xCAFEF00D);                    // A -> way 0, dirty
    load(0x10080);                                 // B -> way 1, (A is now least recently used) 

    Access e = load(0x10100);                      // C: set full, evicts LRU = A
    EXPECT_FALSE(e.hit);
    EXPECT_TRUE(e.wb);                             
    EXPECT_EQ(e.wb_addr, 0x10000u);                // A written back to A's address

    Access r = load(0x10000);                      // A again: evicts LRU = B (clean)
    EXPECT_FALSE(r.wb);                            
    EXPECT_EQ(r.data, 0xCAFEF00Du);                // A's value came back from memory
}

// evicting a clean line does not write anything back
TEST_F(Sa2CacheTestbench, CleanLineNotWrittenBack)
{
    load(0x10000);                      // A
    load(0x10080);                      // B
    EXPECT_FALSE(load(0x10100).wb);     // C evicts clean A: no write-back
    EXPECT_EQ(writebacks, 0);
}

// a miss into an empty (invalid) line never writes back
TEST_F(Sa2CacheTestbench, EmptyLineNotWrittenBack)
{
    EXPECT_FALSE(store(0x10000, 1).wb);            // set 0 was empty
    EXPECT_EQ(writebacks, 0);
}

// textbook Example 8.12: 4 stores to one block -> only 1 write-back,
// when the block is finally evicted
TEST_F(Sa2CacheTestbench, Example8_12_WriteBackCount)
{
    store(0x10200, 1);   // miss (write-allocate)
    store(0x1020C, 2);   // hit
    store(0x10208, 3);   // hit
    store(0x10204, 4);   // hit
    EXPECT_EQ(writebacks, 0);   // nothing sent to memory yet

    load(0x10280);              // B: fills the other way of set 0
    load(0x10300);              // C: evicts the LRU block: the dirty one
    EXPECT_EQ(writebacks, 1);

    // all four values made it to memory
    EXPECT_EQ(load(0x10200).data, 1u);
    EXPECT_EQ(load(0x10204).data, 4u);
    EXPECT_EQ(load(0x10208).data, 3u);
    EXPECT_EQ(load(0x1020C).data, 2u);
}

// empty ways are filled before anything is evicted
TEST_F(Sa2CacheTestbench, FillsEmptyWayFirst)
{
    load(0x10000);                    // A -> way 0
    load(0x10080);                    // B -> way 1 (way 1 was empty)
    EXPECT_TRUE(load(0x10000).hit);   // both still cached
    EXPECT_TRUE(load(0x10080).hit);
}

// textbook Example 8.10: A, B, C in one set -> C evicts A (least recently used)
TEST_F(Sa2CacheTestbench, Example8_10_LruEvictsOldest)
{
    load(0x10000);                    // A
    load(0x10080);                    // B
    load(0x10100);                    // C evicts A
    EXPECT_TRUE(load(0x10080).hit);   // B survived
    EXPECT_FALSE(load(0x10000).hit);  // A was evicted
}

// a hit also counts as "recently used"
TEST_F(Sa2CacheTestbench, LruUpdatedOnHit)
{
    load(0x10000);                    // A
    load(0x10080);                    // B
    load(0x10000);                    // A again (hit) -> B is now LRU
    load(0x10100);                    // C evicts B, not A
    EXPECT_TRUE(load(0x10000).hit);   // A survived
    EXPECT_FALSE(load(0x10080).hit);  // B was evicted
}

int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}