/*
	Project Longshot BMS - variant for ESP32-S3 modules with 8 MB flash and
	octal PSRAM (e.g. the ESP32-S3-DevKitC-1-N8R8 sold by DigiKey).
	Identical to "Longshot BMS" except for the flash size and partition table.

	This file is part of the VESC firmware. GPLv3, see hw_longshot_bms.h.
	*/

#ifndef MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_N8R8_H_
#define MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_N8R8_H_

#define LONGSHOT_VARIANT
#define HW_NAME						"Longshot BMS N8R8"
#define HW_TARGET					"esp32s3_n8r8"

#include "hw_longshot_bms.h"

#endif /* MAIN_HWCONF_LONGSHOT_HW_LONGSHOT_BMS_N8R8_H_ */
