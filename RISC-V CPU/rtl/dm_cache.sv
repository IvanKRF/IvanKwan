// Direct-mapped data cache
//  16 sets x 16 byte blocks, set by OFFSET_BITS / SET_BITS
//  write-back (dirty bit), write-allocate on a store miss
//  misses are serviced in the same cycle; main memory reads are asynchronous
// address: | tag [16:8] | set [7:4] | offset [3:0] |

module dm_cache #(
    parameter int ADDR_WIDTH    = 17,
    parameter int OFFSET_BITS   = 4,
    parameter int SET_BITS      = 4,
    localparam int BLOCK_BITS   = 8 * (1 << OFFSET_BITS)
) (
    // CPU side
    input logic     [ADDR_WIDTH-1:0]            addr,
    input logic     [31:0]                      WriteData,
    input logic                                 MemWrite,
    input logic                                 MemRead,
    input logic                                 clk,
    input logic     [2:0]                       funct3,
    output logic    [31:0]                      ReadData,
    output logic                                hit,
    
    // Memory side
    input logic     [BLOCK_BITS-1:0]            mem_rdata,
    output logic    [ADDR_WIDTH-1:0]            mem_raddr,
    output logic                                mem_we,
    output logic    [ADDR_WIDTH-1:0]            mem_waddr,
    output logic    [BLOCK_BITS-1:0]            mem_wdata
);

localparam int SETS         = 1 << SET_BITS;                        // 16
localparam int TAG_BITS     = ADDR_WIDTH - SET_BITS - OFFSET_BITS;  // 9

// storage: one line per set
logic                   valid   [SETS];
logic                   dirty   [SETS];
logic [TAG_BITS-1:0]    tags    [SETS];
logic [BLOCK_BITS-1:0]  data    [SETS];

// address split
logic [TAG_BITS-1:0]    tag;
logic [SET_BITS-1:0]    set;
logic [OFFSET_BITS-1:0] offset;

assign offset   = addr[OFFSET_BITS-1:0];                    // [3:0]
assign set      = addr[SET_BITS+OFFSET_BITS-1:OFFSET_BITS]; // [7:4]
assign tag      = addr[ADDR_WIDTH-1:SET_BITS+OFFSET_BITS];  // [16:8]

// hit check
assign hit = tag == tags[set] && valid[set];

// block select and fill address
logic [BLOCK_BITS-1:0] block;           // block = cached line on a hit, block from main memory on a miss
assign block = hit == 1 ? data[set] : mem_rdata;
assign mem_raddr = {tag, set, {OFFSET_BITS{1'b0}}};

// load: pick bytes from block
logic [7:0]     rd_byte;
logic [15:0]    rd_half;
logic [31:0]    rd_word;

assign rd_byte = block[8*offset +: 8];
assign rd_half = block[8*offset +: 16];
assign rd_word = block[8*offset +: 32];

always_comb begin
        case (funct3)
            3'b000: ReadData = {{24{rd_byte[7]}},  rd_byte};    //lb
            3'b001: ReadData = {{16{rd_half[15]}}, rd_half};    //lh
            3'b010: ReadData = rd_word;                         //lw
            3'b100: ReadData = {24'b0, rd_byte};                //lbu
            3'b101: ReadData = {16'b0, rd_half};                //lhu
            default: ReadData = rd_word;
        endcase
    end

// write-back: on a miss, if the old line is valid and dirty,
// send it back to memory at its old address
assign mem_we       = (MemRead || MemWrite) && !hit && valid[set] && dirty[set];    // evicting a dirty line: write it back
assign mem_wdata    = data[set];                                                    // the old dirty block
assign mem_waddr    = {tags[set], set, {OFFSET_BITS{1'b0}}};                        // to its old address

// store merge
logic [BLOCK_BITS-1:0] new_block;

always_comb begin
    new_block = block;
    case (funct3)
        3'b000: new_block[8*offset +: 8]    = WriteData[7:0];   // sb
        3'b001: new_block[8*offset +: 16]   = WriteData[15:0];  // sh
        3'b010: new_block[8*offset +: 32]   = WriteData[31:0];  // sw
        default: ;
    endcase
end   

// fill and store
always_ff @(posedge clk) begin
    // on a store miss both ifs run, the later '<=' wins
    if (MemRead || MemWrite) begin 
        // Any miss: bring the block in
        if (!hit) begin             
            tags[set]   <= tag;
            valid[set]  <= 1;
            data[set]   <= block;   // block = mem_rdata on a miss
            dirty[set]  <= 0;
        end
        // Any store
        if (MemWrite) begin         // the store writes into it
            data[set]   <= new_block;
            dirty[set]  <= 1;
        end
    end
end

// valid / dirty reset
initial begin
    for (int i = 0; i < SETS; i++) begin
        valid[i] = 0;
        dirty[i] = 0;
    end
end

endmodule
