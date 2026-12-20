// SPDX-License-Identifier: GPL-2.0-only
/* Existing first-stage init loads one module and verifies its gauge result. */
#include "gauge.c"
#include "klimt_accel.h"

extern struct i2c_driver klimt_panel_driver;
static bool panel_registered, accel_registered;

static int __init board_init(void)
{
	int rc = platform_driver_register(&gauge_driver);

	if (rc)
		return rc;
	rc = i2c_add_driver(&klimt_panel_driver);
	panel_registered = !rc;
	if (rc)
		pr_warn("klimt touchkey register failed %d\n", rc);
	rc = klimt_accel_init();
	accel_registered = !rc;
	if (rc)
		pr_warn("klimt accelerometer register failed %d\n", rc);
	return 0;
}

static void __exit board_exit(void)
{
	if (accel_registered)
		klimt_accel_exit();
	if (panel_registered)
		i2c_del_driver(&klimt_panel_driver);
	platform_driver_unregister(&gauge_driver);
}

module_init(board_init);
module_exit(board_exit);
MODULE_DESCRIPTION("SM-T700 R10 gauge, touchkey and accelerometer");
