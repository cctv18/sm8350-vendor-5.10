// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *
 * Self-contained peripheral authentication service loader for the EVA core.
 *
 * The generic MDT loader is a separate module on this platform and its
 * configuration leaves the SCM client interface stubbed out, so the EVA
 * driver performs the ELF32 relocation and the PAS handshake itself.
 */

#include <linux/elf.h>
#include <linux/firmware.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/sizes.h>
#include <linux/slab.h>
#include <linux/firmware/qcom/qcom_scm.h>

#include "cvp_comm_def.h"
#include "msm_cvp_debug.h"
#include "cvp_pas.h"

#define CVP_PAS_TYPE_MASK	0x7000000
#define CVP_PAS_TYPE_HASH	0x2000000
#define CVP_PAS_RELOCATABLE	0x8000000

static bool cvp_pas_phdr_valid(const struct elf32_phdr *phdr)
{
	if (phdr->p_type != PT_LOAD)
		return false;

	if ((phdr->p_flags & CVP_PAS_TYPE_MASK) == CVP_PAS_TYPE_HASH)
		return false;

	if (!phdr->p_memsz)
		return false;

	return true;
}

static int cvp_pas_header_valid(const struct firmware *fw)
{
	const struct elf32_hdr *ehdr;
	size_t phend;

	if (fw->size < sizeof(*ehdr))
		return -EINVAL;

	ehdr = (const struct elf32_hdr *)fw->data;

	if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG))
		return -EINVAL;

	if (ehdr->e_phentsize != sizeof(struct elf32_phdr))
		return -EINVAL;

	phend = (size_t)ehdr->e_phoff +
		(size_t)ehdr->e_phnum * sizeof(struct elf32_phdr);
	if (phend > fw->size)
		return -EINVAL;

	if (ehdr->e_shnum) {
		size_t shend;

		if (ehdr->e_shentsize != sizeof(struct elf32_shdr))
			return -EINVAL;

		shend = (size_t)ehdr->e_shoff +
			(size_t)ehdr->e_shnum * sizeof(struct elf32_shdr);
		if (shend > fw->size)
			return -EINVAL;
	}

	return 0;
}

/**
 * cvp_pas_metadata() - build the header plus hash segment blob
 * @fw: firmware image
 * @len: receives the blob length
 *
 * TrustZone expects the ELF header immediately followed by the hash segment,
 * with no padding in between.
 */
static void *cvp_pas_metadata(const struct firmware *fw, size_t *len)
{
	const struct elf32_hdr *ehdr = (const struct elf32_hdr *)fw->data;
	const struct elf32_phdr *phdrs = (const struct elf32_phdr *)(ehdr + 1);
	size_t ehdr_size, hash_size, hash_offset;
	void *data;

	if (ehdr->e_phnum < 2)
		return ERR_PTR(-EINVAL);

	if (phdrs[0].p_type == PT_LOAD)
		return ERR_PTR(-EINVAL);

	if ((phdrs[1].p_flags & CVP_PAS_TYPE_MASK) != CVP_PAS_TYPE_HASH)
		return ERR_PTR(-EINVAL);

	ehdr_size = phdrs[0].p_filesz;
	hash_size = phdrs[1].p_filesz;

	data = kmalloc(ehdr_size + hash_size, GFP_KERNEL);
	if (!data)
		return ERR_PTR(-ENOMEM);

	if (ehdr_size + hash_size == fw->size)
		hash_offset = phdrs[0].p_filesz;
	else
		hash_offset = phdrs[1].p_offset;

	memcpy(data, fw->data, ehdr_size);
	memcpy(data + ehdr_size, fw->data + hash_offset, hash_size);

	*len = ehdr_size + hash_size;

	return data;
}

/**
 * cvp_pas_load() - authenticate and copy an EVA firmware image
 * @dev: device requesting the firmware
 * @fw: firmware image
 * @name: firmware name, used for split segment files
 * @pas_id: PAS identifier of the subsystem
 * @mem_region: mapped region receiving the image
 * @mem_phys: physical address of @mem_region
 * @mem_size: size of @mem_region
 */
int cvp_pas_load(struct device *dev, const struct firmware *fw, const char *name,
		 int pas_id, void *mem_region, phys_addr_t mem_phys,
		 size_t mem_size)
{
	const struct elf32_hdr *ehdr = (const struct elf32_hdr *)fw->data;
	const struct elf32_phdr *phdrs = (const struct elf32_phdr *)(ehdr + 1);
	const struct elf32_phdr *phdr;
	phys_addr_t min_addr = PHYS_ADDR_MAX;
	phys_addr_t max_addr = 0;
	phys_addr_t mem_reloc;
	size_t name_len = strlen(name);
	char *seg_name = NULL;
	bool relocate = false;
	void *metadata;
	size_t metadata_len = 0;
	int i, ret;

	ret = cvp_pas_header_valid(fw);
	if (ret)
		return ret;

	if (name_len <= 4)
		return -EINVAL;

	for (i = 0; i < ehdr->e_phnum; i++) {
		phdr = &phdrs[i];

		if (!cvp_pas_phdr_valid(phdr))
			continue;

		if (phdr->p_flags & CVP_PAS_RELOCATABLE)
			relocate = true;

		if (phdr->p_paddr < min_addr)
			min_addr = phdr->p_paddr;

		if (phdr->p_paddr + phdr->p_memsz > max_addr)
			max_addr = ALIGN(phdr->p_paddr + phdr->p_memsz,
					 SZ_4K);
	}

	if (min_addr == PHYS_ADDR_MAX || max_addr <= min_addr)
		return -EINVAL;

	if (max_addr - min_addr > mem_size) {
		dev_err(dev, "firmware needs %pa, region has %zu bytes\n",
			&(phys_addr_t){ max_addr - min_addr }, mem_size);
		return -EINVAL;
	}

	metadata = cvp_pas_metadata(fw, &metadata_len);
	if (IS_ERR(metadata))
		return PTR_ERR(metadata);

	ret = qcom_scm_pas_init_image(pas_id, metadata, metadata_len);
	kfree(metadata);
	if (ret) {
		dev_err(dev, "PAS init image failed: %d\n", ret);
		return ret;
	}

	if (relocate) {
		ret = qcom_scm_pas_mem_setup(pas_id, mem_phys,
					     max_addr - min_addr);
		if (ret) {
			dev_err(dev, "PAS mem setup failed: %d\n", ret);
			return ret;
		}
		mem_reloc = min_addr;
	} else {
		mem_reloc = mem_phys;
	}

	seg_name = kstrdup(name, GFP_KERNEL);
	if (!seg_name)
		return -ENOMEM;

	for (i = 0; i < ehdr->e_phnum; i++) {
		const struct firmware *seg_fw;
		ssize_t offset;
		void *ptr;

		phdr = &phdrs[i];

		if (!cvp_pas_phdr_valid(phdr))
			continue;

		offset = phdr->p_paddr - mem_reloc;
		if (offset < 0 || offset + phdr->p_memsz > mem_size) {
			dev_err(dev, "segment %d outside memory region\n", i);
			ret = -EINVAL;
			break;
		}

		if (phdr->p_filesz > phdr->p_memsz) {
			dev_err(dev, "segment %d file size exceeds memory\n", i);
			ret = -EINVAL;
			break;
		}

		ptr = mem_region + offset;

		if (phdr->p_filesz && phdr->p_offset < fw->size) {
			if (phdr->p_offset + phdr->p_filesz > fw->size) {
				dev_err(dev, "segment %d truncated in %s\n",
					i, name);
				ret = -EINVAL;
				break;
			}
			memcpy(ptr, fw->data + phdr->p_offset,
			       phdr->p_filesz);
		} else if (phdr->p_filesz) {
			snprintf(seg_name + name_len - 3, 4, "b%02d", i);
			ret = request_firmware_into_buf(&seg_fw, seg_name, dev,
							ptr,
							phdr->p_filesz);
			if (ret) {
				dev_err(dev, "failed to load %s: %d\n",
					seg_name, ret);
				break;
			}
			if (seg_fw->size != phdr->p_filesz) {
				dev_err(dev, "segment %d of %s truncated\n", i,
					seg_name);
				release_firmware(seg_fw);
				ret = -EINVAL;
				break;
			}
			release_firmware(seg_fw);
		}

		if (phdr->p_memsz > phdr->p_filesz)
			memset(ptr + phdr->p_filesz, 0,
			       phdr->p_memsz - phdr->p_filesz);
	}

	kfree(seg_name);

	if (ret)
		return ret;

	return qcom_scm_pas_auth_and_reset(pas_id);
}
