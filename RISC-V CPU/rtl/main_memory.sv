/*  Main memory behind the data cache: 128KB, moves whole blocks
    Async block read (cache fill), clocked block write (write-back)
    data.hex is loaded at 0x10000 (PDF data region)
*/
module main_memory #(
    parameter int ADDR_WIDTH = 17,
    parameter int BLOCK_BYTES = 16
) (
    input logic                         clk,
    // fill: read a block (async)
    input logic [ADDR_WIDTH-1:0]        raddr, // block-aligned
    output logic [8*BLOCK_BYTES-1:0]    rdata, // async read 
    // write back: write a block on posedge clk
    input logic                         we,     
    input logic [ADDR_WIDTH-1:0]        waddr, // block-aligned
    input logic [8*BLOCK_BYTES-1:0]     wdata
);

logic [7:0] mem [0:(1<<ADDR_WIDTH)-1];
initial $readmemh ("data.hex", mem,'h10000);

// read: async
always_comb begin
    for (int k = 0; k < BLOCK_BYTES; k++)
        rdata[8*k +: 8] = mem[raddr + ADDR_WIDTH'(k)];
end

// write: on clk edge
always_ff @(posedge clk)
    if (we)
        for (int k = 0; k < BLOCK_BYTES; k++)
            mem[waddr + ADDR_WIDTH'(k)] <= wdata[8*k +: 8]; //8 bits starting at bit 8*k; byte k of the block

endmodule
