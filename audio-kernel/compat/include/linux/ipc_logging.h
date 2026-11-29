/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef _AUDIO_COMPAT_IPC_LOGGING_H
#define _AUDIO_COMPAT_IPC_LOGGING_H
#include <linux/kernel.h>
/* The GKI kernel does not export the downstream IPC logging service to modules.
 * APR logging is diagnostic only; keep the call sites compilable. */
static inline void *ipc_log_context_create(int pages, const char *name, ...)
{
	return NULL;
}
static inline void ipc_log_string(void *ctx, const char *fmt, ...) { }
static inline void ipc_log_context_destroy(void *ctx) { }
#endif
