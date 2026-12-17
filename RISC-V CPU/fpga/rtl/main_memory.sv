/* verilator lint_off UNUSED */
/*  Main memory behind the data cache: 128KB, moves whole blocks
    Block read and write on the falling edge (maps to FPGA block RAM)
    data is loaded at 0x10000 (PDF data region)
*/
module main_memory #(
    parameter int ADDR_WIDTH = 17,
    parameter int BLOCK_BYTES = 16
) (
    input logic                         clk,
    // fill: read a block 
    input logic [ADDR_WIDTH-1:0]        raddr, // block-aligned
    output logic [8*BLOCK_BYTES-1:0]    rdata, // read on falling edge
    // write back: write a block
    input logic                         we,     
    input logic [ADDR_WIDTH-1:0]        waddr, // block-aligned
    input logic [8*BLOCK_BYTES-1:0]     wdata
);

localparam int OFFSET_BITS  = $clog2(BLOCK_BYTES);              // 4
localparam int BLOCKS       = (1 << ADDR_WIDTH) / BLOCK_BYTES;  // 8192

logic [8*BLOCK_BYTES-1:0] mem [0:BLOCKS-1];     // one entry = one block

`ifdef VERILATOR
// Simulation: load data.hex byte by byte, then pack 16 bytes into each block
// byte k of a block sits at bits[8k +:8], same order as before
logic [7:0] bytes [0:(1<<ADDR_WIDTH)-1];
initial begin
    for (int i = 0; i < (1 << ADDR_WIDTH); i++)
        bytes[i] = 8'h00;
    $readmemh("data.hex", bytes,'h10000);
    for (int b = 0; b < BLOCKS; b++)
        for (int k = 0; k < BLOCK_BYTES; k++)
            mem[b][8*k +:8] = bytes[b*BLOCK_BYTES + k];
end
`else
// Quartus: data_blocks.hex is already one 16-byte block per line
// (byte 0 on the right), so it loads straight into mem with no loops
// 'h1000 = block number of address 0x10000 (0x10000 / 16)
initial $readmemh ("data_blocks.hex", mem, 'h1000);
`endif

// read and write on the falling edge
always_ff @(negedge clk) begin
    rdata <= mem[raddr[ADDR_WIDTH-1:OFFSET_BITS]];
    if (we)
        mem[waddr[ADDR_WIDTH-1:OFFSET_BITS]] <= wdata;
end

endmodule
