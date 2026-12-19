// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "sample.h"

struct fixture {
	unsigned char id, range, frame[6];
	int calls, fail_at, result;
};

static int replay(void *ctx, unsigned char reg, unsigned char *dst, int len)
{
	struct fixture *f = ctx;
	const unsigned char *src = NULL;

	switch (++f->calls) {
	case 1:
		assert(reg == 0x00 && len == 1);
		src = &f->id;
		break;
	case 2:
		assert(reg == 0x0f && len == 1);
		src = &f->range;
		break;
	case 3:
		assert(reg == 0x02 && len == 6);
		src = f->frame;
		break;
	default:
		assert(0);
	}
	if (f->fail_at == f->calls)
		return f->result;
	memcpy(dst, src, len);
	return len;
}

static void reject(struct fixture f, int rc, int calls)
{
	int xyz[] = {9, 8, 7};

	assert(sample_p4(&f, replay, xyz) == rc);
	assert(f.calls == calls);
	assert(xyz[0] == 9 && xyz[1] == 8 && xyz[2] == 7);
}

int main(void)
{
	const struct fixture good = {.id = 0xfa, .range = 3, .frame = {1,0,1,0,1,0}};
	struct fixture f;
	int xyz[3];

	for (int stage = 1; stage <= 3; stage++) {
		f = good;
		f.fail_at = stage;
		f.result = -ETIMEDOUT;
		reject(f, -ETIMEDOUT, stage);
		f.result = stage == 3 ? 5 : 0;
		reject(f, -EIO, stage);
	}
	f = good;
	f.id = 0xfb;
	reject(f, -ENODEV, 1);
	f = good;
	f.range = 5;
	reject(f, -ERANGE, 2);
	for (int i = 0; i < 3; i++) {
		f = good;
		f.frame[i * 2] = 0;
		reject(f, -EAGAIN, 3);
		for (int n = -2048; n <= 2047; n++) {
			unsigned int bits = (unsigned int)n & 4095;

			f = good;
			f.frame[i * 2] = ((bits & 15) << 4) | 15;
			f.frame[i * 2 + 1] = bits >> 4;
			assert(sample_p4(&f, replay, xyz) == 0 && f.calls == 3);
			for (int j = 0; j < 3; j++)
				assert(xyz[j] == (i != j ? 0 : i == 1 ? n : -n));
		}
	}
	puts("PASS 12288 signed P4 axis cases and 11 fail-closed traces");
}
