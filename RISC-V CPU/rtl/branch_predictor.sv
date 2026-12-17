    module branch_predictor #(
    parameter int unsigned N = 8
)(
    input logic clk,
    input logic rst,
    input logic [31:0] PCF,              // PCF (from fetch stage)
    input logic BranchE,                // branch instr in exec stage
    input logic JumpE,                  // jump instr in exec stage
    input logic JalrE,                  // jalr instr in exec stage (to be ignored)
    input logic [31:0] PCE,              // PCE (from exec stage)so i
    input logic [31:0] PCTargetE,       //  target from exec stage
    input logic [1:0]  PCSrcE,           // tells us actual outcome of branch unit
    output logic [31:0] PredPCNextF    // predict next pc
);

    // btb of size 2^n is indexed by bottom n bits of pc

    logic [N-1:0] fetch_idx, exec_idx;
    logic update_taken, update_en;
    
    // define fsm states
    typedef enum logic[1:0] {STRONGLY_NOT_TAKEN, WEAKLY_NOT_TAKEN, WEAKLY_TAKEN, STRONGLY_TAKEN} my_state;
    my_state current_state, next_state;

    // branch target buffer
    // each entry has {branch pc, target, taken state}
    typedef struct packed {
        logic [31:0] pc;        // pc of branch instruction
        logic [31:0] target;    // target of branch
        my_state state;      // taken/not taken state
        logic valid;            // valid bit 
    } btb_entry_t;

    btb_entry_t btb [2 ** N];

    // last 2 bits are always 00 and thus ignored
    assign fetch_idx = PCF[N+1:2];

    // predict (fetch stage)
    always_comb begin 
        PredPCNextF = PCF + 32'd4;
        if (btb[fetch_idx].pc == PCF && btb[fetch_idx].valid) begin
            if (btb[fetch_idx].state == STRONGLY_TAKEN || btb[fetch_idx].state == WEAKLY_TAKEN) begin
                PredPCNextF = btb[fetch_idx].target; 
            end                            
        end
    end
    

    assign exec_idx = PCE[N+1:2];
    assign current_state = btb[exec_idx].state;
    assign update_en = (BranchE | JumpE) & !JalrE;     // only update btb for branch / jump instruction
    assign update_taken = PCSrcE != 2'b00;  // if a branch was actually taken during exec stage

    // next state logic
    always_comb 
        case (current_state)
            STRONGLY_TAKEN:     if (update_taken)  next_state = STRONGLY_TAKEN;
                                else   next_state = WEAKLY_TAKEN;
            WEAKLY_TAKEN:       if (update_taken)  next_state = STRONGLY_TAKEN;
                                else   next_state = WEAKLY_NOT_TAKEN;
            WEAKLY_NOT_TAKEN:   if (update_taken)  next_state = WEAKLY_TAKEN;
                                else   next_state = STRONGLY_NOT_TAKEN;
            STRONGLY_NOT_TAKEN: if (update_taken)  next_state = WEAKLY_NOT_TAKEN;
                                else   next_state = STRONGLY_NOT_TAKEN;
            default: next_state = WEAKLY_NOT_TAKEN;
        endcase

        
    // update btb (exec stage)
    always_ff @(posedge clk, posedge rst) begin 
        if (rst) begin
            // clear all valid bits  
            btb <= ('{default: '0});
        end
        else if (update_en) begin
            if (btb[exec_idx].pc == PCE && btb[exec_idx].valid) begin
                // branch in table, update
                btb[exec_idx].state <= next_state;
                btb[exec_idx].target <= PCTargetE;
            end else if (update_taken) begin
                // branch not in table, create new entry if branch taken
                btb[exec_idx].state <= WEAKLY_TAKEN; // since branch was already taken, start as weakly taken
                btb[exec_idx].target <= PCTargetE;
                btb[exec_idx].valid <= 1;
                btb[exec_idx].pc <= PCE;
            end
        end
    end
    
    



endmodule
