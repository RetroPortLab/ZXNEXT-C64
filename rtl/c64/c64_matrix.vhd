-- NEXTC64: the C64 keyboard's matrix, in place of MiSTer's PS/2 decoder.  The
-- control CPU's firmware (fw/c64keys.c) turns the Next's and a PC keyboard's
-- keys into it: bit (PA line x 8 + PB line), 1 = pressed.  Read from either
-- side, with the joysticks on the same lines, as on a C64.   GPL-3.0
library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.numeric_std.ALL;

entity c64_matrix is
	port (
		clk    : in  std_logic;
		keys   : in  std_logic_vector(63 downto 0);
		joyA   : in  unsigned(6 downto 0);     -- port 1 (0 = pressed)
		joyB   : in  unsigned(6 downto 0);     -- port 2
		pai    : in  unsigned(7 downto 0);
		pbi    : in  unsigned(7 downto 0);
		pao    : out unsigned(7 downto 0);
		pbo    : out unsigned(7 downto 0)
	);
end c64_matrix;

architecture rtl of c64_matrix is
begin
	process(clk)
		variable a, b : unsigned(7 downto 0);
	begin
		if rising_edge(clk) then
			a := pai;
			b := pbi;
			for i in 0 to 7 loop
				for j in 0 to 7 loop
					if keys(i * 8 + j) = '1' then
						if pbi(j) = '0' then a(i) := '0'; end if;
						if pai(i) = '0' then b(j) := '0'; end if;
					end if;
				end loop;
			end loop;
			for i in 0 to 4 loop
				a(i) := a(i) and joyB(i);
				b(i) := b(i) and joyA(i);
			end loop;
			pao <= a;
			pbo <= b;
		end if;
	end process;
end rtl;
