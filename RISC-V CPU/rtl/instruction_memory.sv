module instruction_memory #(
    parameter logic [31:0] BASE_ADDR = 32'hBFC0_0000,
    parameter int unsigned MEM_BYTES = 4096
) (
    input logic [31:0] pc, // Byte address from the program counter
    output logic [31:0] instr // 32-bit instruction at that address
);

    logic [7:0] mem [0:MEM_BYTES-1]; // Program memory, one byte per entry
    logic [31:0] byte_offset; // Byte index relative to BASE_ADDR

    initial $readmemh("program.hex", mem);

    assign byte_offset = pc - BASE_ADDR;
    assign instr = {mem[byte_offset + 3], mem[byte_offset + 2], mem[byte_offset + 1], mem[byte_offset]};

endmodule
