// AmigaNext: Verilog replacement for rtl/minimig/dpram.vhd (true dual-port
// block RAM, write-first, one clock).  ide.v instantiates dpram without its
// enable/cs ports; through the VHDL entity Vivado evidently did not apply the VHDL
// defaults ('1'), so the Gayle data FIFO read back 0xFFFF on hardware and
// hard disks never worked.  Here the unused ports simply don't matter.
module dpram #(parameter addr_width = 8, parameter data_width = 8, parameter mem_init_file = " ")
(
	input                       clock,
	input      [addr_width-1:0] address_a,
	input      [data_width-1:0] data_a,
	input                       enable_a,
	input                       wren_a,
	output reg [data_width-1:0] q_a,
	input                       cs_a,
	input      [addr_width-1:0] address_b,
	input      [data_width-1:0] data_b,
	input                       enable_b,
	input                       wren_b,
	output reg [data_width-1:0] q_b,
	input                       cs_b
);

(* ram_style = "block" *) reg [data_width-1:0] ram [0:(2**addr_width)-1];

always @(posedge clock) begin
	if (wren_a) begin ram[address_a] <= data_a; q_a <= data_a; end
	else q_a <= ram[address_a];
end

always @(posedge clock) begin
	if (wren_b) begin ram[address_b] <= data_b; q_b <= data_b; end
	else q_b <= ram[address_b];
end

endmodule
