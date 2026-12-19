/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef KLIMT_SAMPLE_H
#define KLIMT_SAMPLE_H

/* Callback returns bytes transferred or a negative errno. */
typedef int (*read_regs_fn)(void *, unsigned char, unsigned char *, int);

static inline int axis12(const unsigned char *pair)
{
	int bits = (pair[1] << 4) | (pair[0] >> 4);

	return bits >= 2048 ? bits - 4096 : bits;
}

/* One BMA255 frame. Only publish all three P4 axes together on success. */
static inline int sample_p4(void *ctx, read_regs_fn read_regs, int xyz[3])
{
	unsigned char data[6];
	int rc;

	rc = read_regs(ctx, 0x00, data, 1);
	if (rc != 1)
		return rc < 0 ? rc : -EIO;
	if (data[0] != 0xfa)
		return -ENODEV;

	rc = read_regs(ctx, 0x0f, data, 1);
	if (rc != 1)
		return rc < 0 ? rc : -EIO;
	if ((data[0] & 0x0f) != 3)
		return -ERANGE;

	rc = read_regs(ctx, 0x02, data, sizeof(data));
	if (rc != sizeof(data))
		return rc < 0 ? rc : -EIO;
	if (!(data[0] & data[2] & data[4] & 1))
		return -EAGAIN;

	xyz[0] = -axis12(data);
	xyz[1] = axis12(data + 2);
	xyz[2] = -axis12(data + 4);
	return 0;
}
#endif
