// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "accel_protocol.h"

struct chip {
	unsigned char reg[256];
	unsigned char log[16];
	unsigned int writes, reads;
	unsigned int fail_read, fail_write;
	bool ignore;
};

static int read_byte(void *ctx, unsigned char reg)
{
	struct chip *chip = ctx;

	if (++chip->reads == chip->fail_read)
		return -ETIMEDOUT;
	return chip->reg[reg];
}

static int write_byte(void *ctx, unsigned char reg, unsigned char value)
{
	struct chip *chip = ctx;

	assert(chip->reg[0] == 0xfa && reg >= 0x0f && reg <= 0x12);
	assert(chip->writes < sizeof(chip->log));
	chip->log[chip->writes++] = reg;
	if (chip->writes == chip->fail_write)
		return -EIO;
	if (!chip->ignore)
		chip->reg[reg] = value;
	return 0;
}

static void settle(void) {}

static void protocol_test(void)
{
	const struct chip initial = {
		.reg = { [0] = 0xfa, [0x0f] = 0xaf, [0x10] = 0xec,
			 [0x11] = 0x9a, [0x12] = 0xc1 },
	};
	struct chip chip = initial;
	struct klimt_acc_io io = { &chip, read_byte, write_byte, settle };
	const unsigned int delays[] = {
		KLIMT_ACC_MIN_NS, 20000000, 50000000, 66000000, KLIMT_ACC_MAX_NS,
	};
	const unsigned char expected[] = {0x0b, 0x0a, 0x09, 0x08, 0x08};
	const unsigned char wake[] = {0x11, 0x12, 0x0f, 0x10};

	for (int active = 0; active < 2; active++) {
		chip = initial;
		chip.reg[0] = 0xfb;
		assert(klimt_acc_config(&io, active, delays[0]) == -ENODEV);
		assert(chip.writes == 0 && chip.reads == 1);
	}
	for (unsigned int i = 1; i <= 9; i++) {
		chip = initial;
		chip.fail_read = i;
		assert(klimt_acc_config(&io, true, delays[0]) == -ETIMEDOUT);
		assert(chip.reads == i);
	}
	for (unsigned int i = 1; i <= 4; i++) {
		chip = initial;
		chip.fail_write = i;
		assert(klimt_acc_config(&io, true, delays[0]) == -EIO);
		assert(chip.writes == i);
	}
	chip = initial;
	chip.ignore = true;
	assert(klimt_acc_config(&io, true, delays[0]) == -EIO);
	assert(chip.writes == 1);
	for (unsigned int i = 0; i < sizeof(expected); i++) {
		chip = initial;
		assert(klimt_acc_config(&io, true, delays[i]) == 0);
		assert(chip.writes == sizeof(wake) && !memcmp(chip.log, wake, sizeof(wake)));
		assert(chip.reg[0x0f] == 0xa3 && chip.reg[0x10] == (0xe0 | expected[i]));
		assert(chip.reg[0x11] == 0x1a && chip.reg[0x12] == 0x81);
		assert(klimt_acc_config(&io, true, delays[i]) == 0 && chip.writes == 4);
		chip.reg[0x12] |= 0x40;
		assert(klimt_acc_config(&io, false, delays[i]) == 0);
		assert(chip.writes == 6 && chip.log[4] == 0x12 && chip.log[5] == 0x11);
		assert(chip.reg[0x11] == 0x9a && chip.reg[0x12] == 0x81);
		assert(klimt_acc_config(&io, true, delays[i]) == 0);
		assert(chip.reg[0x11] == 0x1a);
	}
}

int main(void)
{
	unsigned char frame[] = {1, 0, 1, 0, 1, 0};
	int xyz[3] = {7, 8, 9};

	protocol_test();
	assert(klimt_acc_unpack(frame, -ENXIO, xyz) == -ENXIO);
	assert(klimt_acc_unpack(frame, 5, xyz) == -EIO);
	for (int i = 0; i < 3; i++) {
		frame[2 * i] = 0;
		assert(klimt_acc_unpack(frame, 6, xyz) == -EAGAIN);
		frame[2 * i] = 1;
	}
	assert(xyz[0] == 7 && xyz[1] == 8 && xyz[2] == 9);
	for (int i = 0; i < 3; i++) {
		for (int n = -2048; n <= 2047; n++) {
			unsigned int bits = (unsigned int)n & 4095;

			frame[2 * i] = ((bits & 15) << 4) | 1;
			frame[2 * i + 1] = bits >> 4;
			assert(klimt_acc_unpack(frame, 6, xyz) == 0);
			for (int j = 0; j < 3; j++)
				assert(xyz[j] == (i != j ? 0 : i == 1 ? n : -n));
		}
		frame[2 * i] = 1;
		frame[2 * i + 1] = 0;
	}
	puts("PASS BMA255 ID, masked writes, readback, suspend/resume, delay, I/O errors and 12288 P4 axis cases");
}
