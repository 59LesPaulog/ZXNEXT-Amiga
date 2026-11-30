// Xilinx-inferable replacement for the Altera altsyncram colour table
// used by denise_colortable.v: 256 x 32, byte-enabled write port,
// separate read port, one shared clock enable, old data on mixed
// read/write, unregistered output.
//
// GPL-3.0 (matches the Minimig sources it replaces)

module denise_colortable_ram_mf (
	input  [3:0]  byteena_a,
	input         clock,
	input  [31:0] data,
	input         enable,
	input  [7:0]  rdaddress,
	input  [7:0]  wraddress,
	input         wren,
	output reg [31:0] q
);

(* ram_style = "block" *) reg [31:0] mem [0:255];

integer i;
initial for (i = 0; i < 256; i = i + 1) mem[i] = 32'd0;

always @(posedge clock) begin
	if (enable) begin
		if (wren) begin
			if (byteena_a[0]) mem[wraddress][ 7: 0] <= data[ 7: 0];
			if (byteena_a[1]) mem[wraddress][15: 8] <= data[15: 8];
			if (byteena_a[2]) mem[wraddress][23:16] <= data[23:16];
			if (byteena_a[3]) mem[wraddress][31:24] <= data[31:24];
		end
		q <= mem[rdaddress];
	end
end

endmodule
