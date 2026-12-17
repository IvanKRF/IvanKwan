module pipeline_reg #(
    parameter int unsigned WIDTH = 32
) (
    input logic clk,
    input logic rst,
    input logic en,
    input logic clr,
    input logic [WIDTH-1:0] d,
    output logic [WIDTH-1:0] q
);

    always_ff @(posedge clk, posedge rst) begin
        if (rst)
            q <= '0;
        else if (clr) 
            q <= '0;
        else if (en)
            q <= d;
    end

endmodule
