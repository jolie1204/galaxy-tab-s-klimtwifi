/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef KLIMT_ACCEL_PROTOCOL_H
#define KLIMT_ACCEL_PROTOCOL_H

#include "sample.h"

#define KLIMT_ACC_MIN_NS 10000000U
#define KLIMT_ACC_MAX_NS 1000000000U

/* Register accesses for the BMA255 half of the BMI055. */
struct klimt_acc_io {
	void *ctx;
	int (*read)(void *ctx, unsigned char reg);
	int (*write)(void *ctx, unsigned char reg, unsigned char value);
	void (*settle)(void);
};

static inline int klimt_acc_update(const struct klimt_acc_io *io,
				   unsigned char reg, unsigned char mask,
				   unsigned char bits)
{
	int val = io->read(io->ctx, reg);
	int err;

	if (val < 0)
		return val;
	if ((val & mask) == bits)
		return 0;
	err = io->write(io->ctx, reg, (val & ~mask) | bits);
	if (err)
		return err;
	io->settle();
	val = io->read(io->ctx, reg);
	if (val < 0)
		return val;
	return (val & mask) == bits ? 0 : -EIO;
}

/* Preserve the vendor ordering of the low-power and mode registers. */
static inline int klimt_acc_config(const struct klimt_acc_io *io,
				   bool active, unsigned int ns)
{
	int rc = io->read(io->ctx, 0x00);

	if (rc < 0)
		return rc;
	if (rc != 0xfa)
		return -ENODEV;
	if (!active) {
		rc = klimt_acc_update(io, 0x12, 0x40, 0);
		return rc ? rc : klimt_acc_update(io, 0x11, 0xe0, 0x80);
	}
	rc = klimt_acc_update(io, 0x11, 0xe0, 0);
	if (!rc)
		rc = klimt_acc_update(io, 0x12, 0x40, 0);
	if (!rc)
		rc = klimt_acc_update(io, 0x0f, 0x0f, 3); /* ±2 g */
	if (!rc) {
		/* 62.5, 31.25, 15.63 or 7.81 Hz, output rate is twice BW. */
		unsigned char bw = ns < 16000000 ? 0x0b :
				   ns < 32000000 ? 0x0a :
				   ns < 64000000 ? 0x09 : 0x08;

		rc = klimt_acc_update(io, 0x10, 0x1f, bw);
	}
	return rc;
}

static inline int klimt_acc_unpack(const unsigned char *frame, int len, int xyz[3])
{
	if (len != 6)
		return len < 0 ? len : -EIO;
	if (!(frame[0] & frame[2] & frame[4] & 1))
		return -EAGAIN;
	xyz[0] = -axis12(frame);
	xyz[1] = axis12(frame + 2);
	xyz[2] = -axis12(frame + 4);
	return 0;
}
#endif
