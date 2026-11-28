// AmigaNext: IDE part of MiSTer's hps_ext.v for Minimig (pinned 2024
// version), on the control CPU's host port.  Commands on the UIO channel:
//   0x61  write: address word (0xF0xx / 0xF1xx = Gayle port 0 / 1), 0, data...
//   0x62  read:  address word, 0, then each read returns a register word
//   0x63  status: reply = {4'hE, 6'b0, ide_req}
//
// Original: Copyright (c) 2020 Alexey Melnikov, GPL-3.0

module host_ide
(
	input             clk,
	input             io_uio,
	input             io_strobe,
	input      [15:0] io_din,
	output reg [15:0] io_dout = 0,

	input      [15:0] ide_din,
	output reg [15:0] ide_dout = 0,
	output reg  [4:0] ide_addr = 0,
	output reg        ide_rd = 0,
	output reg        ide_wr = 0,
	input       [5:0] ide_req
);

reg [15:0] cmd = 0;
reg  [4:0] byte_cnt = 0;
reg        ide_cs = 0;

always @(posedge clk) begin
	{ide_rd, ide_wr} <= 0;
	if ((ide_rd | ide_wr) & ~&ide_addr[3:0]) ide_addr <= ide_addr + 1'd1;

	if (~io_uio) begin
		io_dout  <= 0;
		byte_cnt <= 0;
		ide_cs   <= 0;
	end
	else if (io_strobe) begin
		io_dout <= 0;
		if (~&byte_cnt) byte_cnt <= byte_cnt + 1'd1;
		ide_dout <= io_din;

		if (byte_cnt == 1) begin
			ide_addr <= {io_din[8], io_din[3:0]};
			ide_cs   <= (io_din[15:9] == 7'b1111000);
		end

		if (byte_cnt == 0) begin
			cmd <= io_din;
			if (io_din == 'h63) io_dout <= {4'hE, 6'd0, ide_req};
		end
		else begin
			case (cmd)
				'h61: if (byte_cnt >= 3) ide_wr <= ide_cs;
				'h62: if (byte_cnt >= 3 && ide_cs) begin
				          io_dout <= ide_din;
				          ide_rd  <= 1;
				      end
				default: ;
			endcase
		end
	end
end

`ifdef SIM_TRACE
always @(posedge clk) begin
	if (ide_rd) $display("host_ide: rd addr %0d data %04x", ide_addr, ide_din);
	if (ide_wr) $display("host_ide: wr addr %0d data %04x", ide_addr, ide_dout);
end
`endif

endmodule
