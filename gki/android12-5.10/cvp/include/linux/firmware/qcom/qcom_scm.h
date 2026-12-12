/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * SCM client interface for the vendor CVP module.
 *
 * The GKI tree only compiles the SCM client when CONFIG_QCOM_SCM is set in
 * the kernel configuration.  On this platform the client is provided as the
 * out-of-tree qcom-scm module, so the declarations are repeated here instead
 * of inheriting the empty CONFIG_QCOM_SCM=n stubs.
 */
#ifndef _CVP_QCOM_SCM_H
#define _CVP_QCOM_SCM_H

#include <linux/types.h>

struct qcom_scm_vmperm {
	int vmid;
	int perm;
};

extern bool qcom_scm_is_available(void);
extern int qcom_scm_set_remote_state(u32 state, u32 id);
extern int qcom_scm_pas_init_image(u32 peripheral, const void *metadata,
				   size_t size);
extern int qcom_scm_pas_mem_setup(u32 peripheral, phys_addr_t addr,
				  phys_addr_t size);
extern int qcom_scm_pas_auth_and_reset(u32 peripheral);
extern int qcom_scm_pas_shutdown(u32 peripheral);
extern int qcom_scm_assign_mem(phys_addr_t mem_addr, size_t mem_sz,
			       unsigned int *src,
			       const struct qcom_scm_vmperm *newvm,
			       unsigned int dest_cnt);

#endif /* _CVP_QCOM_SCM_H */
