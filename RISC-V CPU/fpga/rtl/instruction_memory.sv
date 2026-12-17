/* verilator lint_off UNUSED */
module instruction_memory #(
    parameter logic [31:0] BASE_ADDR = 32'hBFC0_0000,
    parameter int unsigned MEM_BYTES = 4096,
    parameter PROG_FILE = "program.hex"
) (
    input  logic        clk,
    input  logic [31:0] pc,     // byte address from the program counter
    output logic [31:0] instr   // instruction at that address
);
    localparam int WORDS = MEM_BYTES / 4;
    logic [31:0] rom [0:WORDS-1];   // one entry = one instruction

    // load program.hex byte by byte, pack 4 bytes into each word (little-endian)
    logic [7:0] bytes [0:MEM_BYTES-1];
    initial begin
        for (int i = 0; i < MEM_BYTES; i++)
            bytes[i] = 8'h00;
        $readmemh(PROG_FILE, bytes);
        for (int w = 0; w < WORDS; w++)
            rom[w] = {bytes[4*w+3], bytes[4*w+2], bytes[4*w+1], bytes[4*w]};
    end

    logic [31:0] byte_offset;
    assign byte_offset = pc - BASE_ADDR;

    // read on the falling edge: maps to FPGA block RAM (ROM)
    always_ff @(negedge clk)
        instr <= rom[byte_offset[$clog2(MEM_BYTES)-1:2]];
endmodule
