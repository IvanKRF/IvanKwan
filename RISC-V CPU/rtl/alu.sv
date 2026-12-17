module alu #(
    parameter int unsigned DATA_WIDTH = 32
) (
    input logic [3:0]                ctrl,      // control signal {funct7[5], funct3}
    input logic [DATA_WIDTH-1:0]     a, b,      // operands
    output logic [DATA_WIDTH-1:0]    out,       // result
    // output flags for branch decision
    output logic                     zero, 
    output logic                     lt,
    output logic                     ltu
);


    always_comb begin  
        case (ctrl) 
            4'b0_000: out = a + b;          // ADD 
            4'b1_000: out = a - b;          // SUB
            4'b0_001: out = a << b[4:0];    // SLL (shift left logical), shift amt = last 5 bits
            4'b0_010: out = ($signed(a) < $signed(b)) ? 1 : 0; // SLT (set less than)
            4'b0_011: out = (a < b) ? 1 : 0; //SLTU (set less than unsigned)
            4'b0_100: out = a ^ b;          // XOR
            4'b0_101: out = a >> b[4:0];    // SRL (right right logical), shift amt = last 5 bits
            4'b1_101: out = $signed(a) >>> b[4:0]; // SRA (shift right arithmetic), shift amt = last 5 bits
            4'b0_110: out = a | b;          // OR
            4'b0_111: out = a & b;          // AND
            4'b1_111: out = b;              // LUI, shifting handled by sign extend function
            default:  out = 0;
        endcase
    end

    assign zero = a == b;
    assign lt = $signed(a) < $signed(b);    
    assign ltu = a < b;                     

    
endmodule
