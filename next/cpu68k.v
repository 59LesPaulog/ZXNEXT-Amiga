// AmigaNext 68000 CPU: fx68k wired straight to the Minimig chip bus.
//
// The MiSTer core's cpu_wrapper also carries TG68K (68020/030), caches and
// fast RAM; none of that fits or is needed for an A500, so the 68000 is
// connected directly, the same way cpu_wrapper does in its 68000 mode.
//
// fx68k runs on clk_sys (28.375 MHz) with phase enables at 7.09 MHz.
// MiSTer generates the phases on clk_114 relative to the rising edge of c1;
// the effective sample points there are c1 + 2 and c1 + 4 clk_sys periods,
// which is what is reproduced here.
//
// GPL-3.0

module cpu68k
(
	input         clk,        // clk_sys
	input         reset,      // active high (minimig _cpu_reset inverted)
	input         c1,

	output [23:1] addr,
	output [15:0] dout,
	input  [15:0] din,
	output        as_n,
	output        uds_n,
	output        lds_n,
	output        rw,
	input         dtack_n,
	input   [2:0] ipl_n,
	output        reset_out_n
);

reg c1_d = 0;
reg [1:0] k = 0;

always @(posedge clk) begin
	c1_d <= c1;
	if (c1 & ~c1_d) k <= 2'd1;
	else            k <= k + 2'd1;
end

wire ph1 = (k == 2'd1) & ~reset;
wire ph2 = (k == 2'd3) & ~reset;

wire [2:0] fc;

fx68k cpu
(
	.clk     (clk),
	.enPhi1  (ph1),
	.enPhi2  (ph2),

	.extReset(reset),
	.pwrUp   (reset),
	.oRESETn (reset_out_n),
	.HALTn   (1'b1),

	.eRWn    (rw),
	.ASn     (as_n),
	.LDSn    (lds_n),
	.UDSn    (uds_n),
	.DTACKn  (dtack_n),

	.FC0     (fc[0]),
	.FC1     (fc[1]),
	.FC2     (fc[2]),

	.VPAn    (~&fc),          // autovector interrupt acknowledge
	.BERRn   (1'b1),
	.BRn     (1'b1),
	.BGACKn  (1'b1),
	.IPL0n   (ipl_n[0]),
	.IPL1n   (ipl_n[1]),
	.IPL2n   (ipl_n[2]),

	.iEdb    (din),
	.oEdb    (dout),
	.eab     (addr)
);

endmodule
