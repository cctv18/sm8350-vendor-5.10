// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2016-2017, The Linux Foundation. All rights reserved.
 */

#include <linux/module.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <soc/qcom/service-locator.h>
#include <soc/qcom/service-notifier.h>
#include "audio_pdr.h"

static struct pd_qmi_client_data audio_pdr_services[AUDIO_PDR_DOMAIN_MAX] = {
	{	/* AUDIO_PDR_DOMAIN_ADSP */
		.client_name = "audio_pdr_adsp",
		.service_name = "avs/audio"
	}
};

static struct servreg_loc_entry_v01 audio_pdr_domains[AUDIO_PDR_DOMAIN_MAX];
static DEFINE_MUTEX(audio_pdr_lock);
static bool audio_pdr_ready;

struct srcu_notifier_head audio_pdr_cb_list;

static int audio_pdr_locator_callback(struct notifier_block *this,
				      unsigned long opcode, void *data)
{
	struct pd_qmi_client_data *pd = data;
	unsigned long pdr_state = AUDIO_PDR_FRAMEWORK_DOWN;

	mutex_lock(&audio_pdr_lock);
	audio_pdr_ready = false;
	if (opcode == LOCATOR_UP && pd && pd->total_domains == 1 &&
	    pd->domain_list) {
		/* Locator response storage is released as soon as we return. */
		audio_pdr_domains[AUDIO_PDR_DOMAIN_ADSP] = pd->domain_list[0];
		audio_pdr_services[AUDIO_PDR_DOMAIN_ADSP] = *pd;
		audio_pdr_services[AUDIO_PDR_DOMAIN_ADSP].domain_list =
			&audio_pdr_domains[AUDIO_PDR_DOMAIN_ADSP];
		audio_pdr_ready = true;
		pdr_state = AUDIO_PDR_FRAMEWORK_UP;
	}
	mutex_unlock(&audio_pdr_lock);
	srcu_notifier_call_chain(&audio_pdr_cb_list, pdr_state, NULL);
	return NOTIFY_OK;
}

static struct notifier_block audio_pdr_locator_nb = {
	.notifier_call = audio_pdr_locator_callback,
	.priority = 0,
};

/**
 * audio_pdr_register -
 *        register to PDR framework
 *
 * @nb: notifier block
 *
 * Returns 0 on success or error on failure
 */
int audio_pdr_register(struct notifier_block *nb)
{
	if (nb == NULL) {
		pr_err("%s: Notifier block is NULL\n", __func__);
		return -EINVAL;
	}
	{
		int ret = srcu_notifier_chain_register(&audio_pdr_cb_list, nb);
		if (!ret) {
			__module_get(THIS_MODULE);
			if (READ_ONCE(audio_pdr_ready))
				nb->notifier_call(nb, AUDIO_PDR_FRAMEWORK_UP, NULL);
		}
		return ret;
	}
}
EXPORT_SYMBOL(audio_pdr_register);

/**
 * audio_pdr_deregister -
 *        Deregister from PDR framework
 *
 * @nb: notifier block
 *
 * Returns 0 on success or error on failure
 */
int audio_pdr_deregister(struct notifier_block *nb)
{
	if (nb == NULL) {
		pr_err("%s: Notifier block is NULL\n", __func__);
		return -EINVAL;
	}
	{
		int ret = srcu_notifier_chain_unregister(&audio_pdr_cb_list, nb);
		if (!ret)
			module_put(THIS_MODULE);
		return ret;
	}
}
EXPORT_SYMBOL(audio_pdr_deregister);

void *audio_pdr_service_register(int domain_id,
				 struct notifier_block *nb, int *curr_state)
{
	struct servreg_loc_entry_v01 entry;

	if (domain_id < 0 || domain_id >= AUDIO_PDR_DOMAIN_MAX ||
	    !nb || !curr_state)
		return ERR_PTR(-EINVAL);
	mutex_lock(&audio_pdr_lock);
	if (!audio_pdr_ready) {
		mutex_unlock(&audio_pdr_lock);
		return ERR_PTR(-EAGAIN);
	}
	entry = audio_pdr_domains[domain_id];
	mutex_unlock(&audio_pdr_lock);
	return service_notif_register_notifier(entry.name, entry.instance_id,
					      nb, curr_state);
}
EXPORT_SYMBOL(audio_pdr_service_register);

int audio_pdr_service_deregister(void *service_handle,
	struct notifier_block *nb)
{
	int ret;

	if (service_handle == NULL) {
		pr_err("%s: service handle is NULL\n", __func__);
		ret = -EINVAL;
		goto done;
	}

	ret = service_notif_unregister_notifier(
		service_handle, nb);
	if (ret < 0)
		pr_err("%s: Failed to deregister service ret %d\n",
			__func__, ret);
done:
	return ret;
}
EXPORT_SYMBOL(audio_pdr_service_deregister);

static int __init audio_pdr_subsys_init(void)
{
	srcu_init_notifier_head(&audio_pdr_cb_list);
	return 0;
}

static int __init audio_pdr_late_init(void)
{
	int ret;

	audio_pdr_subsys_init();

	ret = get_service_location(
		audio_pdr_services[AUDIO_PDR_DOMAIN_ADSP].client_name,
		audio_pdr_services[AUDIO_PDR_DOMAIN_ADSP].service_name,
		&audio_pdr_locator_nb);
	if (ret < 0) {
		pr_err("%s get_service_location failed ret %d\n",
			__func__, ret);
		srcu_notifier_call_chain(&audio_pdr_cb_list,
					 AUDIO_PDR_FRAMEWORK_DOWN, NULL);
	}

	return ret;
}
module_init(audio_pdr_late_init);

static void __exit audio_pdr_late_exit(void)
{
	/* The locator owns the queued callback until its work has returned. */
	service_locator_sync();
	cleanup_srcu_struct(&audio_pdr_cb_list.srcu);
}
module_exit(audio_pdr_late_exit);

MODULE_DESCRIPTION("PDR framework driver");
MODULE_LICENSE("GPL v2");
