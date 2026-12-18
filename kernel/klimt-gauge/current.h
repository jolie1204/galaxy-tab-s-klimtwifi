/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef KLIMT_CURRENT_H
#define KLIMT_CURRENT_H

/* MAX17050, Samsung KLIMT_WIFI calibration. Signed 1.5625 uV / 10 mOhm.
 * Keep the sign of battery current. This is not USB input current.
 */
static inline int klimt_current_ua(unsigned short raw)
{
	int counts = raw & 0x8000 ? (int)raw - 65536 : (int)raw;

	return counts * 625 / 4;
}

/* Require both readings outside a 20 mA noise margin in the same
 * direction. Never infer external supply presence or a full battery.
 */
static inline int klimt_flow(int instant_ua, int average_ua)
{
	if (instant_ua > 20000 && average_ua > 20000)
		return 1;
	if (instant_ua < -20000 && average_ua < -20000)
		return -1;
	return 0;
}
#endif
