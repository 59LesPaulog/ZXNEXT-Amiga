// AmigaNext clock generation for the ZX Spectrum Next (Artix-7)
//
// 50 MHz board oscillator -> MMCM, VCO = 50 / 5 * 85.125 = 851.25 MHz
//   clk_114  = 851.25 / 7.5 = 113.500 MHz  SRAM controller (4 x clk_sys)
//   clk_sys  = 851.25 / 30  =  28.375 MHz  Amiga chipset, 68000, video
//   clk_tmds = 851.25 / 6   = 141.875 MHz  DVI serialiser (5 x clk_sys, DDR)
//   clk_ph   = 851.25 / 30  =  28.375 MHz, +31.5 deg (~3 ns) for the VGA DAC data
//   clk_soc  = 851.25 / 30  =  28.375 MHz  (same as clk_sys; PicoRV32 runs here)
//
// 28.375 MHz is 6 ppm away from the real PAL 28.37516 MHz.
//
// GPL-3.0

module clocks
(
	input  clk_50,
	output clk_sys,
	output clk_114,
	output clk_tmds,
	output clk_ph,
	output locked
);

wire clkfb, clkfb_buf;
wire c0, c1, c2, c3;

MMCME2_BASE #(
	.BANDWIDTH        ("OPTIMIZED"),
	.CLKIN1_PERIOD    (20.0),
	.DIVCLK_DIVIDE    (5),
	.CLKFBOUT_MULT_F  (85.125),
	.CLKFBOUT_PHASE   (0.0),
	.CLKOUT0_DIVIDE_F (7.5),     // 113.5 MHz
	.CLKOUT1_DIVIDE   (30),      // 28.375 MHz
	.CLKOUT2_DIVIDE   (6),       // 141.875 MHz
	.CLKOUT0_PHASE    (0.0),
	.CLKOUT1_PHASE    (0.0),
	.CLKOUT2_PHASE    (0.0),
	.CLKOUT3_DIVIDE   (30),      // 28.375 MHz, delayed
	.CLKOUT3_PHASE    (31.5),
	.STARTUP_WAIT     ("FALSE")
) mmcm (
	.CLKIN1   (clk_50),
	.CLKFBIN  (clkfb_buf),
	.CLKFBOUT (clkfb),
	.CLKFBOUTB(),
	.CLKOUT0  (c0),
	.CLKOUT0B (),
	.CLKOUT1  (c1),
	.CLKOUT1B (),
	.CLKOUT2  (c2),
	.CLKOUT2B (),
	.CLKOUT3  (c3),
	.CLKOUT3B (),
	.CLKOUT4  (),
	.CLKOUT5  (),
	.CLKOUT6  (),
	.LOCKED   (locked),
	.PWRDWN   (1'b0),
	.RST      (1'b0)
);

BUFG bfb (.I(clkfb), .O(clkfb_buf));
BUFG b0  (.I(c0),    .O(clk_114));
BUFG b1  (.I(c1),    .O(clk_sys));
BUFG b2  (.I(c2),    .O(clk_tmds));
BUFG b3  (.I(c3),    .O(clk_ph));

endmodule
