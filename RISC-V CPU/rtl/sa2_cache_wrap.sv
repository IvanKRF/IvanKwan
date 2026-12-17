// Test wrapper: sa2_cache connected to main_memory, so the pair can be
// tested together. Exposes the write-back signals so the testbench can
// see when a dirty block is sent back to memory.
module sa2_cache_wrap #(
    parameter int ADDR_WIDTH  = 17,
    parameter int OFFSET_BITS = 4,
    parameter int SET_BITS    = 3
) (
    input  logic                  clk,
    // CPU side (same as dm_cache)
    input  logic [ADDR_WIDTH-1:0] addr,
    input  logic [31:0]           WriteData,
    input  logic                  MemWrite,
    input  logic                  MemRead,
    input  logic [2:0]            funct3,
    output logic [31:0]           ReadData,
    output logic                  hit,
    // write-back, for observing evictions
    output logic                  wb,
    output logic [ADDR_WIDTH-1:0] wb_addr
);
    localparam int BLOCK_BITS = 8 * (1 << OFFSET_BITS);

    logic [ADDR_WIDTH-1:0] mem_raddr;
    logic [BLOCK_BITS-1:0] mem_rdata, mem_wdata;

    sa2_cache #(
        .ADDR_WIDTH(ADDR_WIDTH),
        .OFFSET_BITS(OFFSET_BITS),
        .SET_BITS(SET_BITS)
    ) sa2cache (
        .clk(clk),
        .addr(addr),
        .WriteData(WriteData),
        .MemWrite(MemWrite),
        .MemRead(MemRead),
        .funct3(funct3),
        .ReadData(ReadData),
        .hit(hit),
        .mem_rdata(mem_rdata),
        .mem_raddr(mem_raddr),
        .mem_we(wb),
        .mem_waddr(wb_addr),
        .mem_wdata(mem_wdata)
    );

    main_memory #(
        .ADDR_WIDTH(ADDR_WIDTH),
        .BLOCK_BYTES(1 << OFFSET_BITS)
    ) mainmem (
        .clk(clk),
        .raddr(mem_raddr),
        .rdata(mem_rdata),
        .we(wb),
        .waddr(wb_addr),
        .wdata(mem_wdata)
    );
endmodule
