// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "current.h"

int main(void)
{
	int raw;
	for (raw = 0; raw <= 65535; raw++) {
		int signed_raw = raw < 32768 ? raw : raw - 65536;
		int ua = klimt_current_ua(raw);
		assert(ua == (int)(signed_raw * 156.25));
		assert(klimt_flow(ua, ua) == (ua > 20000) - (ua < -20000));
		assert(klimt_flow(ua, -ua) == 0);
		assert(klimt_flow(0, ua) == 0);
		assert(klimt_flow(ua, 0) == 0);
	}
	assert(klimt_current_ua(0xffff) == -156);
	assert(klimt_current_ua(0x1900) == 1000000);
	assert(klimt_current_ua(0xe700) == -1000000);
	assert(klimt_flow(20000, 50000) == 0);
	assert(klimt_flow(-50000, -20000) == 0);
	puts("PASS: 65536 current codes, direction and deadband");
}
