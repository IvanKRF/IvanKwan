module data_memory #(
    parameter int unsigned MEM_BYTES = 131072
) (
    /* verilator lint_off UNUSED */
    input logic     [31:0]  ALUResult,          // Result from ALU
    /* verilator lint_on UNUSED */
    input logic     [31:0]  WriteData,          // Write data from RegFile
    input logic             clk,                // clk
    input logic             WriteEnable,        // WE
    input logic     [2:0]   funct3,              // instr[14:12], selects size and sign
    output logic    [31:0]  ReadData            // Data read from data mem
);

    logic [7:0] mem [0:MEM_BYTES-1]; // Data memory, one byte per entry
    logic [16:0] byte_offset; // Byte index 

    initial $readmemh("data.hex", mem, 17'h10000);

    assign byte_offset = ALUResult[16:0];

    // LOAD, async read

    logic[7:0]  rd_byte;
    logic[15:0] rd_half;
    logic[31:0] rd_word;

    assign rd_byte = mem[byte_offset];
    assign rd_half = {mem[byte_offset + 17'd1], mem[byte_offset]};
    assign rd_word = {mem[byte_offset + 17'd3], mem[byte_offset + 17'd2], mem[byte_offset + 17'd1], mem[byte_offset]};

    always_comb 
        case (funct3)
            3'b000: ReadData = {{24{rd_byte[7]}},  rd_byte};    //lb
            3'b001: ReadData = {{16{rd_half[15]}}, rd_half};    //lh
            3'b010: ReadData = rd_word;                         //lw
            3'b100: ReadData = {24'b0, rd_byte};                //lbu
            3'b101: ReadData = {16'b0, rd_half};                //lhu
            default: ReadData = rd_word;
        endcase
    
    

    always_ff @(posedge clk)
        if (WriteEnable) begin
            case (funct3)
            3'b000: begin
                mem[byte_offset]            <= WriteData[7:0];
            end
            3'b001: begin
                mem[byte_offset]            <= WriteData[7:0];
                mem[byte_offset + 17'd1]    <= WriteData[15:8];
            end
            3'b010: begin
                mem[byte_offset]            <= WriteData[7:0];
                mem[byte_offset + 17'd1]    <= WriteData[15:8];
                mem[byte_offset + 17'd2]    <= WriteData[23:16];
                mem[byte_offset + 17'd3]    <= WriteData[31:24];
            end
            default: ; // no write
        endcase
    end

endmodule
