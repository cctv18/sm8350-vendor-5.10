# SPDX-License-Identifier: GPL-2.0-only
obj-m := q6_pdr_dlkm.o q6_notifier_dlkm.o
q6_pdr_dlkm-y := audio_pdr.o
q6_notifier_dlkm-y := audio_notifier.o audio_ssr.o
ccflags-y += -I$(src)/include -I$(src)/../services/include -I$(src)/../pil/include
ccflags-y += -DCONFIG_MSM_QDSP6_PDR=1 -DCONFIG_MSM_QDSP6_SSR=1
ccflags-y += -DCONFIG_MSM_QDSP6_NOTIFIER=1 -DCONFIG_MSM_SUBSYSTEM_RESTART=1
ccflags-y += -DCONFIG_MSM_SERVICE_LOCATOR=1 -DCONFIG_MSM_SERVICE_NOTIFIER=1

obj-m += apr_dlkm.o snd_event_dlkm.o
apr_dlkm-y := apr.o apr_v2.o apr_tal_rpmsg.o
snd_event_dlkm-y := snd_event.o
ccflags-y += -I$(src)/../../../audio-kernel/include
ccflags-y += -I$(src)/../../../audio-kernel/include/uapi
ccflags-y += -I$(src)/../../../audio-kernel/include/uapi/audio
ccflags-y += -DCONFIG_SND_EVENT=1
