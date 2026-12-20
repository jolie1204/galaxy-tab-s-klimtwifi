// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include "touchkey.h"

int main(void)
{
	unsigned int mode, held, byte;
	assert(klimt_keys(0, 2, 0) == 2);
	assert(klimt_keys(1, 2, 1) == 0);
	assert(klimt_keys(1, 5, 0) == 3);
	assert(klimt_keys(1, 6, 1) == 2);
	assert(klimt_keys(1, 9, 2) == 1);
	assert(klimt_keys(1, 10, 3) == 0);
	assert(klimt_keys(2, 2, 0) == -1);
	for (mode = 0; mode < 2; ++mode)
		for (held = 0; held < 4; ++held)
			for (byte = 0; byte < 256; ++byte) {
				int result = klimt_keys(mode, byte, held);
				unsigned int v = byte & 15;
				int expected = -1;
				if (mode && v % 4 != 3 && v / 4 != 3) {
					int released = (v & 10) >> 1;
					int on = ((held & 2) << 1) | (held & 1);
					on = (on | (v & 5)) & ~released;
					expected = ((on & 4) >> 1) | (on & 1);
				}
				if (!mode && (v == 1 || v == 2))
					expected = held | v;
				if (!mode && (v == 9 || v == 10))
					expected = held & ~(v - 8);
				assert(result == expected);
			}
	return 0;
}
