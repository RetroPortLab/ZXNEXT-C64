-- NEXTC64: the 1541's 6502 (T65) behind plain ports, so that the
-- SystemVerilog around it can hold it (Vivado won't pass T65's debug record
-- through a mixed-language boundary).
-- GPL-3.0 (Tyke / Retro Port Lab)
library IEEE;
use IEEE.std_logic_1164.all;

entity c1541_cpu is
	port(
		clk    : in  std_logic;
		res_n  : in  std_logic;
		enable : in  std_logic;
		irq_n  : in  std_logic;
		so_n   : in  std_logic;
		r_w_n  : out std_logic;
		a      : out std_logic_vector(15 downto 0);
		din    : in  std_logic_vector(7 downto 0);
		dout   : out std_logic_vector(7 downto 0)
	);
end c1541_cpu;

architecture rtl of c1541_cpu is
	signal a24 : std_logic_vector(23 downto 0);
begin
	a <= a24(15 downto 0);
	cpu : entity work.T65
	port map(
		Mode => "00", Res_n => res_n, Enable => enable, Clk => clk, Rdy => '1', Abort_n => '1',
		IRQ_n => irq_n, NMI_n => '1', SO_n => so_n, R_W_n => r_w_n, A => a24, DI => din, DO => dout
	);
end rtl;
