/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _AUDIO_KERNEL_COMPAT_H
#define _AUDIO_KERNEL_COMPAT_H
#include <linux/version.h>
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0)
#define snd_soc_component_read32(component, reg) \
	snd_soc_component_read((component), (reg))
#endif

#endif

#include <linux/types.h>

struct snd_compr_stream;

/* The pause-in-draining policy helper is not part of the 5.10 stable KMI.
 * Keep the upstream default of not pausing while draining.
 */
static inline bool snd_compr_use_pause_in_draining(struct snd_compr_stream *stream)
{
	return false;
}

/*
 * The downstream 5.4 sound core exposed snd_pcm_set_fixed_buffer(); the
 * upstream 5.10 API is snd_pcm_set_managed_buffer() with an explicit maximum
 * size.  A fixed preallocation maps to size == max.
 */
#define snd_pcm_set_fixed_buffer(substream, type, data, size) \
	(snd_pcm_set_managed_buffer((substream), (type), (data), \
				    (size), (size)), 0)

/* 5.4 downstream notifier names, delivered with the same opcode values. */
#define QCOM_SSR_BEFORE_SHUTDOWN 0
#define QCOM_SSR_AFTER_POWERUP   3

/* PM QoS naming used by the 5.4 audio tree; 5.10 uses cpu_latency_qos_*(). */
#define PM_QOS_CPU_DMA_LAT_DEFAULT_VALUE (2000 * USEC_PER_SEC)
#define pm_qos_remove_request(req) cpu_latency_qos_remove_request(req)
#define pm_qos_request_active(req) ((req)->qos != NULL)

/* Downstream ASoC no-host link flags; the stable 5.10 KMI has no equivalent,
 * so the link descriptors no longer carry them.
 */
#define SND_SOC_DAI_LINK_NO_HOST 0x1
#define SND_SOC_DAI_LINK_OPT_HOST 0x2

/* 5.10 dropped the name based snd_soc_get_pcm_runtime() lookup. */
#define msm_audio_get_pcm_runtime_by_name(card, dl_name)		\
({									\
	struct snd_soc_pcm_runtime *__rtd = NULL;			\
	int __i;							\
	for (__i = 0; __i < (card)->num_links; __i++) {			\
		if (!strcmp((card)->dai_link[__i].name, (dl_name))) {	\
			__rtd = snd_soc_get_pcm_runtime((card),		\
					&(card)->dai_link[__i]);	\
			break;						\
		}							\
	}								\
	__rtd;								\
})

