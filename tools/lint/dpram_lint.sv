// lint/size-estimate stand-in for rtl/minimig/dpram.vhd (yosys reads no VHDL)
module dpram #(parameter addr_width=8, parameter data_width=8, parameter mem_init_file=" ")(
	input clock,
	input [addr_width-1:0] address_a, input [data_width-1:0] data_a, input enable_a, input wren_a,
	output [data_width-1:0] q_a, input cs_a,
	input [addr_width-1:0] address_b, input [data_width-1:0] data_b, input enable_b, input wren_b,
	output [data_width-1:0] q_b, input cs_b);
reg [data_width-1:0] mem [0:(2**addr_width)-1];
reg [data_width-1:0] qa, qb;
always @(posedge clock) begin if (wren_a) mem[address_a] <= data_a; qa <= mem[address_a]; end
always @(posedge clock) begin if (wren_b) mem[address_b] <= data_b; qb <= mem[address_b]; end
assign q_a = qa; assign q_b = qb;
endmodule
