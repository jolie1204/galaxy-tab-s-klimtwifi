// SPDX-License-Identifier: GPL-2.0-only
#ifndef KLIMT_TOUCHKEY_H
#define KLIMT_TOUCHKEY_H

/* Bit 0 is Recents, bit 1 is Back. Status bits occupy the upper nibble. */
static inline int klimt_keys(unsigned int dual, unsigned int data, unsigned int held)
{
	unsigned int index, bit;

	if (dual > 1 || data > 255 || held > 3)
		return -1;
	data &= 15;
	if (!dual) {
		index = data & 7;
		if (index != 1 && index != 2)
			return -1;
		return (data & 8) ? held & ~index : held | index;
	}
	for (bit = 1; bit <= 2; bit <<= 1, data >>= 2) {
		switch (data & 3) {
		case 1: held |= bit; break;
		case 2: held &= ~bit; break;
		case 3: return -1;
		}
	}
	return held;
}

#endif
