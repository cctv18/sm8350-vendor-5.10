/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * The GKI kernel does not carry the downstream remoteproc tracepoint.
 * adsprpc only emits it for diagnostics, so compile the call sites out.
 */
#ifndef _TRACE_RPROC_QCOM_H
#define _TRACE_RPROC_QCOM_H

#define trace_rproc_qcom_event(subsys, event, state) do { } while (0)

#endif /* _TRACE_RPROC_QCOM_H */
