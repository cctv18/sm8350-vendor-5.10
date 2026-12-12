// SPDX-License-Identifier: GPL-2.0-only
/*
 * Qualcomm variant of the fixed voltage regulator.  The probe, GPIO and
 * regulator registration paths come from fixed.c; this file only selects
 * the QTI compatible string and registers the proxy consumer.
 */

#define QTI_FIXED_REGULATOR
#include "fixed.c"
