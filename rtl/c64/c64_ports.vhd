-- NEXTC64: the C64 with every port a std_logic or std_logic_vector, so that
-- the Verilog around it (rtl/c64_machine.sv) can be joined to it.  GPL-3.0
library IEEE;
use IEEE.std_logic_1164.all;
use IEEE.numeric_std.all;

entity c64_ports is
	port (
		clk32       : in  std_logic;
		reset_n     : in  std_logic;
		pause       : in  std_logic;
		pause_out   : out std_logic;
		rtc         : in  std_logic_vector(20 downto 0);
		keys        : in  std_logic_vector(63 downto 0);
		ramAddr     : out std_logic_vector(15 downto 0);
		ramDin      : in  std_logic_vector(7 downto 0);
		ramDout     : out std_logic_vector(7 downto 0);
		ramCE       : out std_logic;
		ramWE       : out std_logic;
		io_cycle    : out std_logic;
		ext_cycle   : out std_logic;
		refresh     : out std_logic;
		cia_mode    : in  std_logic;
		turbo_mode  : in  std_logic_vector(1 downto 0);
		turbo_speed : in  std_logic_vector(1 downto 0);
		vic_variant : in  std_logic_vector(1 downto 0);
		ntscMode    : in  std_logic;
		hsync       : out std_logic;
		vsync       : out std_logic;
		palette     : in  std_logic_vector(2 downto 0);
		r           : out std_logic_vector(7 downto 0);
		g           : out std_logic_vector(7 downto 0);
		b           : out std_logic_vector(7 downto 0);
		game        : in  std_logic;
		exrom       : in  std_logic;
		io_rom      : in  std_logic;
		io_ext      : in  std_logic;
		io_data     : in  std_logic_vector(7 downto 0);
		irq_n       : in  std_logic;
		nmi_n       : in  std_logic;
		nmi_ack     : out std_logic;
		romL        : out std_logic;
		romH        : out std_logic;
		UMAXromH    : out std_logic;
		IOE         : out std_logic;
		IOF         : out std_logic;
		dma_req     : in  std_logic;
		dma_cycle   : out std_logic;
		dma_addr    : in  std_logic_vector(15 downto 0);
		dma_dout    : in  std_logic_vector(7 downto 0);
		dma_din     : out std_logic_vector(7 downto 0);
		dma_we      : in  std_logic;
		irq_ext_n   : in  std_logic;
		joyA        : in  std_logic_vector(6 downto 0);
		joyB        : in  std_logic_vector(6 downto 0);
		pot1        : in  std_logic_vector(7 downto 0);
		pot2        : in  std_logic_vector(7 downto 0);
		pot3        : in  std_logic_vector(7 downto 0);
		pot4        : in  std_logic_vector(7 downto 0);
		audio_l     : out std_logic_vector(17 downto 0);
		audio_r     : out std_logic_vector(17 downto 0);
		sid_filter  : in  std_logic_vector(1 downto 0);
		sid_ver     : in  std_logic_vector(1 downto 0);
		sid_mode    : in  std_logic_vector(2 downto 0);
		sid_cfg     : in  std_logic_vector(3 downto 0);
		sid_fc_off_l : in  std_logic_vector(12 downto 0);
		sid_fc_off_r : in  std_logic_vector(12 downto 0);
		sid_ld_clk  : in  std_logic;
		sid_ld_addr : in  std_logic_vector(11 downto 0);
		sid_ld_data : in  std_logic_vector(15 downto 0);
		sid_ld_wr   : in  std_logic;
		sid_digifix : in  std_logic;
		pb_i        : in  std_logic_vector(7 downto 0);
		pb_o        : out std_logic_vector(7 downto 0);
		pa2_i       : in  std_logic;
		pa2_o       : out std_logic;
		pc2_n_o     : out std_logic;
		flag2_n_i   : in  std_logic;
		sp2_i       : in  std_logic;
		sp2_o       : out std_logic;
		sp1_i       : in  std_logic;
		sp1_o       : out std_logic;
		cnt2_i      : in  std_logic;
		cnt2_o      : out std_logic;
		cnt1_i      : in  std_logic;
		cnt1_o      : out std_logic;
		iec_data_o  : out std_logic;
		iec_data_i  : in  std_logic;
		iec_clk_o   : out std_logic;
		iec_clk_i   : in  std_logic;
		iec_atn_o   : out std_logic;
		rom_sel     : out std_logic_vector(1 downto 0);
		cyc         : out std_logic_vector(4 downto 0);
		cass_motor  : out std_logic;
		cass_write  : out std_logic;
		cass_sense  : in  std_logic;
		cass_read   : in  std_logic
	);
end c64_ports;

architecture rtl of c64_ports is
begin
	c64: entity work.fpga64_sid_iec
	port map (
		clk32 => clk32,
		reset_n => reset_n,
		pause => pause,
		pause_out => pause_out,
		rtc => rtc,
		keys => keys,
		std_logic_vector(ramAddr) => ramAddr,
		ramDin => unsigned(ramDin),
		std_logic_vector(ramDout) => ramDout,
		ramCE => ramCE,
		ramWE => ramWE,
		io_cycle => io_cycle,
		ext_cycle => ext_cycle,
		refresh => refresh,
		cia_mode => cia_mode,
		turbo_mode => turbo_mode,
		turbo_speed => turbo_speed,
		vic_variant => vic_variant,
		ntscMode => ntscMode,
		hsync => hsync,
		vsync => vsync,
		palette => unsigned(palette),
		std_logic_vector(r) => r,
		std_logic_vector(g) => g,
		std_logic_vector(b) => b,
		game => game,
		exrom => exrom,
		io_rom => io_rom,
		io_ext => io_ext,
		io_data => unsigned(io_data),
		irq_n => irq_n,
		nmi_n => nmi_n,
		nmi_ack => nmi_ack,
		romL => romL,
		romH => romH,
		UMAXromH => UMAXromH,
		IOE => IOE,
		IOF => IOF,
		dma_req => dma_req,
		dma_cycle => dma_cycle,
		dma_addr => unsigned(dma_addr),
		dma_dout => unsigned(dma_dout),
		std_logic_vector(dma_din) => dma_din,
		dma_we => dma_we,
		irq_ext_n => irq_ext_n,
		joyA => joyA,
		joyB => joyB,
		pot1 => pot1,
		pot2 => pot2,
		pot3 => pot3,
		pot4 => pot4,
		audio_l => audio_l,
		audio_r => audio_r,
		sid_filter => sid_filter,
		sid_ver => sid_ver,
		sid_mode => unsigned(sid_mode),
		sid_cfg => sid_cfg,
		sid_fc_off_l => sid_fc_off_l,
		sid_fc_off_r => sid_fc_off_r,
		sid_ld_clk => sid_ld_clk,
		sid_ld_addr => sid_ld_addr,
		sid_ld_data => sid_ld_data,
		sid_ld_wr => sid_ld_wr,
		sid_digifix => sid_digifix,
		pb_i => unsigned(pb_i),
		std_logic_vector(pb_o) => pb_o,
		pa2_i => pa2_i,
		pa2_o => pa2_o,
		pc2_n_o => pc2_n_o,
		flag2_n_i => flag2_n_i,
		sp2_i => sp2_i,
		sp2_o => sp2_o,
		sp1_i => sp1_i,
		sp1_o => sp1_o,
		cnt2_i => cnt2_i,
		cnt2_o => cnt2_o,
		cnt1_i => cnt1_i,
		cnt1_o => cnt1_o,
		iec_data_o => iec_data_o,
		iec_data_i => iec_data_i,
		iec_clk_o => iec_clk_o,
		iec_clk_i => iec_clk_i,
		iec_atn_o => iec_atn_o,
		rom_sel => rom_sel,
		std_logic_vector(cyc) => cyc,
		cass_motor => cass_motor,
		cass_write => cass_write,
		cass_sense => cass_sense,
		cass_read => cass_read
	);
end rtl;
