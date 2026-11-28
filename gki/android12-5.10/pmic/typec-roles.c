// SPDX-License-Identifier: GPL-2.0
/*
 * Local Type-C role-name helpers for the PMIC Type-C provider.
 *
 * The GKI kernel keeps the Type-C class built in but does not export
 * typec_find_port_power_role()/typec_find_port_data_role(), so the vendor
 * module carries the same string tables and lookups locally.
 */

#include <linux/string.h>
#include <linux/usb/typec.h>

static const char *const mtp_typec_port_power_roles[] = {
	[0 ... TYPEC_PORT_SNK] = "bad",
	[TYPEC_PORT_SRC] = "source",
	[TYPEC_PORT_SNK] = "sink",
};

static const char *const mtp_typec_port_data_roles[] = {
	[0 ... TYPEC_DEVICE] = "bad",
	[TYPEC_HOST] = "host",
	[TYPEC_DEVICE] = "device",
};

int mtp_typec_find_port_power_role(const char *name)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(mtp_typec_port_power_roles); i++)
		if (mtp_typec_port_power_roles[i] &&
		    !strcmp(mtp_typec_port_power_roles[i], name))
			return i;
	return -EINVAL;
}

int mtp_typec_find_port_data_role(const char *name)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(mtp_typec_port_data_roles); i++)
		if (mtp_typec_port_data_roles[i] &&
		    !strcmp(mtp_typec_port_data_roles[i], name))
			return i;
	return -EINVAL;
}
