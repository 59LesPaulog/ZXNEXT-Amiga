// AmigaNext clock generation for the ZX Spectrum Next (Artix-7)
//
// 50 MHz board oscillator -> MMCM, VCO = 50 / 2 * 28.375 = 709.375 MHz
// (CLKFBOUT_MULT_F is limited to 64; 709 MHz suits both -1 and -2 parts)
//   clk_114  = 709.375 / 6.25 = 113.500 MHz  SRAM controller (4 x clk_sys)
//   clk_sys  = 709.375 / 25   =  28.375 MHz  Amiga chipset, CPU, video
//   clk_tmds = 709.375 / 5    = 141.875 MHz  DVI serialiser (5 x clk_sys, DDR)
//   clk_ph   = 709.375 / 25   =  28.375 MHz, +32.4 deg (~3.2 ns) for the VGA DAC data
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
	.DIVCLK_DIVIDE    (2),
	.CLKFBOUT_MULT_F  (28.375),
	.CLKFBOUT_PHASE   (0.0),
	.CLKOUT0_DIVIDE_F (6.25),    // 113.5 MHz
	.CLKOUT1_DIVIDE   (25),      // 28.375 MHz
	.CLKOUT2_DIVIDE   (5),       // 141.875 MHz
	.CLKOUT0_PHASE    (0.0),
	.CLKOUT1_PHASE    (0.0),
	.CLKOUT2_PHASE    (0.0),
	.CLKOUT3_DIVIDE   (25),      // 28.375 MHz, delayed
	.CLKOUT3_PHASE    (32.4),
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
