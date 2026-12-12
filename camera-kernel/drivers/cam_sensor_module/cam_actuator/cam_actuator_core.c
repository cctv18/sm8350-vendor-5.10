// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2017-2020, The Linux Foundation. All rights reserved.
 * Copyright (c) 2024 Qualcomm Innovation Center, Inc. All rights reserved.
 */

#include <linux/module.h>
#include <cam_sensor_cmn_header.h>
#include "cam_actuator_core.h"
#include "cam_sensor_util.h"
#include "cam_trace.h"
#include "cam_common_util.h"
#include "cam_packet_util.h"

static void cam_actuator_vcm_refresh(struct work_struct *work);
static int cam_actuator_write_reg(struct camera_io_master *io, uint32_t addr,
	uint32_t data, uint32_t data_type);

static int vcm_refresh_ms;
module_param(vcm_refresh_ms, int, 0644);
static int vcm_cur_dac = -1;
static struct delayed_work vcm_refresh_work;
static struct cam_actuator_ctrl_t *vcm_refresh_ctrl;
static bool vcm_refresh_ready;
static int vcm_refresh_cnt;
module_param(vcm_refresh_cnt, int, 0644);

int32_t cam_actuator_construct_default_power_setting(
	struct cam_sensor_power_ctrl_t *power_info)
{
	int rc = 0;

	power_info->power_setting_size = 1;
	power_info->power_setting =
		kzalloc(sizeof(struct cam_sensor_power_setting),
			GFP_KERNEL);
	if (!power_info->power_setting)
		return -ENOMEM;

	power_info->power_setting[0].seq_type = SENSOR_VAF;
	power_info->power_setting[0].seq_val = CAM_VAF;
	power_info->power_setting[0].config_val = 1;
	power_info->power_setting[0].delay = 2;

	power_info->power_down_setting_size = 1;
	power_info->power_down_setting =
		kzalloc(sizeof(struct cam_sensor_power_setting),
			GFP_KERNEL);
	if (!power_info->power_down_setting) {
		rc = -ENOMEM;
		goto free_power_settings;
	}

	power_info->power_down_setting[0].seq_type = SENSOR_VAF;
	power_info->power_down_setting[0].seq_val = CAM_VAF;
	power_info->power_down_setting[0].config_val = 0;

	return rc;

free_power_settings:
	kfree(power_info->power_setting);
	power_info->power_setting = NULL;
	power_info->power_setting_size = 0;
	return rc;
}

static int32_t cam_actuator_power_up(struct cam_actuator_ctrl_t *a_ctrl)
{
	int rc = 0;
	struct cam_hw_soc_info  *soc_info =
		&a_ctrl->soc_info;
	struct cam_actuator_soc_private  *soc_private;
	struct cam_sensor_power_ctrl_t *power_info;

	soc_private =
		(struct cam_actuator_soc_private *)a_ctrl->soc_info.soc_private;
	power_info = &soc_private->power_info;

	if ((power_info->power_setting == NULL) &&
		(power_info->power_down_setting == NULL)) {
		CAM_INFO(CAM_ACTUATOR,
			"Using default power settings");
		rc = cam_actuator_construct_default_power_setting(power_info);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Construct default actuator power setting failed.");
			return rc;
		}
	}

	/* Parse and fill vreg params for power up settings */
	rc = msm_camera_fill_vreg_params(
		&a_ctrl->soc_info,
		power_info->power_setting,
		power_info->power_setting_size);
	if (rc) {
		CAM_ERR(CAM_ACTUATOR,
			"failed to fill vreg params for power up rc:%d", rc);
		return rc;
	}

	/* Parse and fill vreg params for power down settings*/
	rc = msm_camera_fill_vreg_params(
		&a_ctrl->soc_info,
		power_info->power_down_setting,
		power_info->power_down_setting_size);
	if (rc) {
		CAM_ERR(CAM_ACTUATOR,
			"failed to fill vreg params power down rc:%d", rc);
		return rc;
	}

	power_info->dev = soc_info->dev;

	rc = cam_sensor_core_power_up(power_info, soc_info);
	if (rc) {
		CAM_ERR(CAM_ACTUATOR,
			"failed in actuator power up rc %d", rc);
		return rc;
	}

	rc = camera_io_init(&a_ctrl->io_master_info);
	if (rc < 0) {
		CAM_ERR(CAM_ACTUATOR, "cci init failed: rc: %d", rc);
		return rc;
	}

	if (!vcm_refresh_ready) {
		INIT_DELAYED_WORK(&vcm_refresh_work, cam_actuator_vcm_refresh);
		vcm_refresh_ready = true;
	}
	/*
	 * The part comes out of reset with its power down bit set, which leaves
	 * the voice coil driver disabled: position writes are latched but the
	 * lens never moves, and a lens that was moved externally relaxes back.
	 * The tuning sequence only programs the position registers, so the bit
	 * has to be cleared here for the driver to stay enabled.
	 */
	rc = cam_actuator_write_reg(&a_ctrl->io_master_info, 0x02, 0x00,
		CAMERA_SENSOR_I2C_TYPE_BYTE);
	if (rc < 0)
		CAM_ERR(CAM_ACTUATOR, "failed to enable vcm driver rc %d", rc);
	else
		CAM_INFO(CAM_ACTUATOR, "vcm driver enabled");

	vcm_refresh_ctrl = a_ctrl;
	if (vcm_refresh_ms)
		schedule_delayed_work(&vcm_refresh_work,
			msecs_to_jiffies(vcm_refresh_ms));

	return rc;
}

static int32_t cam_actuator_power_down(struct cam_actuator_ctrl_t *a_ctrl)
{
	int32_t rc = 0;
	struct cam_sensor_power_ctrl_t *power_info;
	struct cam_hw_soc_info *soc_info = &a_ctrl->soc_info;
	struct cam_actuator_soc_private  *soc_private;

	if (!a_ctrl) {
		CAM_ERR(CAM_ACTUATOR, "failed: a_ctrl %pK", a_ctrl);
		return -EINVAL;
	}

	soc_private =
		(struct cam_actuator_soc_private *)a_ctrl->soc_info.soc_private;
	power_info = &soc_private->power_info;
	soc_info = &a_ctrl->soc_info;

	if (!power_info) {
		CAM_ERR(CAM_ACTUATOR, "failed: power_info %pK", power_info);
		return -EINVAL;
	}
	vcm_refresh_ctrl = NULL;
	cancel_delayed_work_sync(&vcm_refresh_work);

	rc = cam_sensor_util_power_down(power_info, soc_info);
	if (rc) {
		CAM_ERR(CAM_ACTUATOR, "power down the core is failed:%d", rc);
		return rc;
	}

	camera_io_release(&a_ctrl->io_master_info);

	return rc;
}

/*
 * The position is a plain ten bit code programmed with one 16 bit transfer
 * at register 0x03: 0x03 carries D[9:8] and 0x04 carries D[7:0].  A write of
 * 0x0190 reads back as 0x0190, and the tuning data uses the same layout, so
 * the word coming from userspace is forwarded without translation.
 */
#define CAM_ACTUATOR_VCM_DAC_REG	0x03
#define CAM_ACTUATOR_VCM_DAC_MASK	0x3ff

/*
 * Bit 0 of the control register freezes the driver: with it set the coil
 * ignores every position written to 0x03 and the lens simply stays where it
 * was.  Measured on the module, ctrl values with bit 0 set give a frame
 * difference of 2.9 for a full 0..700 sweep while every even value gives
 * 8.0, so the bit is masked on every write and the regulator still gates
 * the supply on power down.
 */
static int vcm_pd_clear = 1;
module_param(vcm_pd_clear, int, 0644);
static int vcm_force_dac = -1;
module_param(vcm_force_dac, int, 0644);
static int vcm_force_raw = -1;
module_param(vcm_force_raw, int, 0644);
/*
 * Bring-up override target.  The platform instantiates more than one
 * actuator, so a global force value would program the wrong lens.  A
 * negative value keeps the override global, otherwise only the actuator
 * whose soc_info.index matches is driven by the force/hold paths.
 */
static int vcm_force_idx = -1;
module_param(vcm_force_idx, int, 0644);
static int vcm_dbg;
module_param(vcm_dbg, int, 0644);
static int vcm_read = -1;
module_param(vcm_read, int, 0644);
static int vcm_dedup = 1;
module_param(vcm_dedup, int, 0644);
static int vcm_last_dac = -1;
static int vcm_last_raw = -1;

/*
 * The lens travel of this module may be mirrored with respect to the
 * direction assumed by the tuning data.  When enabled, the position code
 * is complemented before it reaches the DAC.
 */
static int vcm_dac_invert;
module_param(vcm_dac_invert, int, 0644);

/*
 * The voice coil driver only holds the lens while it keeps receiving
 * position updates: once the autofocus loop converges it stops writing
 * and the lens relaxes back to its rest position within a few hundred
 * milliseconds, which is why a converged preview goes soft again.  Keep
 * the last word and replay it on requests that carry no new settings.
 */
static int vcm_autohold;
module_param(vcm_autohold, int, 0644);
static int vcm_last_word = -1;
static int vcm_autohold_cnt;
module_param(vcm_autohold_cnt, int, 0644);

static struct cam_actuator_ctrl_t *act_dbg_ctrl;
static int vcm_hold;
module_param(vcm_hold, int, 0644);
static int vcm_ctrl = -1;
module_param(vcm_ctrl, int, 0644);

/*
 * Bring-up hook: a single arbitrary register transaction, executed on the
 * next apply request while the stream is running.  The address is consumed
 * after the write so the register is touched exactly once.
 */
static int vcm_reg_addr = -1;
module_param(vcm_reg_addr, int, 0644);
static int vcm_reg_val;
module_param(vcm_reg_val, int, 0644);
static int vcm_reg_word;
module_param(vcm_reg_word, int, 0644);
static int vcm_rd_addr = -1;
module_param(vcm_rd_addr, int, 0644);
static int vcm_rd_word;
module_param(vcm_rd_word, int, 0644);
static int vcm_rep_dac = -1;
module_param(vcm_rep_dac, int, 0644);
static int vcm_rep_ctrl = -1;
module_param(vcm_rep_ctrl, int, 0644);
static int vcm_dump;
module_param(vcm_dump, int, 0644);
/*
 * Bring-up override for the control register.  The vendor sequence leaves
 * the driver in a state where the position is latched but the output stage
 * is idle, so the lens relaxes between autofocus writes.  Pinning the
 * control value keeps the stage enabled for the whole stream.
 */
static int vcm_fix_ctrl = -1;
module_param(vcm_fix_ctrl, int, 0644);
/*
 * Minimum spacing between two position writes during an autofocus ramp.
 * Zero disables the coalescing and keeps the original per-frame writes.
 */
static int vcm_ramp_us;
module_param(vcm_ramp_us, int, 0644);
static ktime_t vcm_ramp_ts;
static int vcm_ramp_dac = -1;
static bool vcm_ramp_pending;

/*
 * Optional linear remap of the position requested by userspace onto the
 * travel actually usable by the module.  The destination range may run in
 * either direction, which is what a mirrored lens needs.
 *
 * Bring-up experiment, disabled by default.  The sensor module blob already
 * carries the factory mapping, so rewriting the codes here desynchronises
 * the AF loop: the tuner keeps its own position state while the coil is
 * driven to a different code, the focus value curve stays flat and CAF
 * parks at the end of the sweep.  Keep the factory codes untouched unless
 * a module is explicitly calibrated for a different stroke.
 */
static int vcm_map_en;
module_param(vcm_map_en, int, 0644);
static int vcm_map_lo = 354;
module_param(vcm_map_lo, int, 0644);
static int vcm_map_hi = 873;
module_param(vcm_map_hi, int, 0644);
static int vcm_map_dlo = 0;
module_param(vcm_map_dlo, int, 0644);
static int vcm_map_dhi = 1023;
module_param(vcm_map_dhi, int, 0644);

/*
 * The GT9764 exposes a 10-bit DAC through register 0x03.  The tuning
 * stream used by this module writes the code as a big-endian 16-bit
 * word, so the default encode is a plain identity.  Some DW9768-style
 * streams pack D[9:2] in the high byte and D[1:0] in bits 7:6 of the
 * low byte; vcm_pack_dw9768 keeps that format available for modules
 * that need it.
 */
static int vcm_pack_dw9768 = 0;
module_param(vcm_pack_dw9768, int, 0644);

static int cam_actuator_vcm_decode(uint32_t data)
{
	return (int)(data & CAM_ACTUATOR_VCM_DAC_MASK);
}

static uint32_t cam_actuator_vcm_encode(int code)
{
	code &= CAM_ACTUATOR_VCM_DAC_MASK;

	if (!vcm_pack_dw9768)
		return (uint32_t)code;

	return (uint32_t)(((code >> 2) << 8) | ((code & 0x3) << 6));
}

static bool cam_actuator_vcm_is_target(struct cam_actuator_ctrl_t *a_ctrl)
{
	if (!a_ctrl)
		return false;

	if (vcm_force_idx < 0)
		return true;

	return vcm_force_idx == (int)a_ctrl->soc_info.index;
}

static int cam_actuator_vcm_remap(int code)
{
	int span = vcm_map_hi - vcm_map_lo;
	int out;

	if (!vcm_map_en || !span)
		return code;

	out = vcm_map_dlo + ((code - vcm_map_lo) *
		(vcm_map_dhi - vcm_map_dlo)) / span;

	if (vcm_map_dlo <= vcm_map_dhi) {
		if (out < vcm_map_dlo)
			out = vcm_map_dlo;
		if (out > vcm_map_dhi)
			out = vcm_map_dhi;
	} else {
		if (out < vcm_map_dhi)
			out = vcm_map_dhi;
		if (out > vcm_map_dlo)
			out = vcm_map_dlo;
	}

	return out;
}

static int cam_actuator_write_reg(struct camera_io_master *io, uint32_t addr,
	uint32_t data, uint32_t data_type)
{
	struct cam_sensor_i2c_reg_array reg;
	struct cam_sensor_i2c_reg_setting set;

	memset(&reg, 0, sizeof(reg));
	memset(&set, 0, sizeof(set));
	reg.reg_addr = addr;
	reg.reg_data = data;
	set.reg_setting = &reg;
	set.size = 1;
	set.addr_type = CAMERA_SENSOR_I2C_TYPE_BYTE;
	set.data_type = data_type;

	return camera_io_dev_write(io, &set);
}

static void cam_actuator_direct_dac(struct camera_io_master *io, int dac, int ctrl)
{
	int rc = 0, rc2 = 0;

	int act_idx = act_dbg_ctrl ? act_dbg_ctrl->soc_info.index : -1;
	int act_master = act_dbg_ctrl ? act_dbg_ctrl->cci_i2c_master : -1;

	if (!io)
		return;

	/*
	 * The VCM control register is byte wide while the DAC register is word
	 * wide, so they cannot share a single i2c write transaction: the setting
	 * carries one data_type for all entries and the second register would be
	 * programmed with the wrong width.
	 */
	if (ctrl >= 0)
		rc = cam_actuator_write_reg(io, 0x02,
			(vcm_pd_clear ? (ctrl & ~BIT(0)) : ctrl) & 0xff,
			CAMERA_SENSOR_I2C_TYPE_BYTE);
	if (vcm_force_raw >= 0)
		rc2 = cam_actuator_write_reg(io, CAM_ACTUATOR_VCM_DAC_REG,
			(uint32_t)vcm_force_raw & 0xffff,
			CAMERA_SENSOR_I2C_TYPE_WORD);
	else
		rc2 = cam_actuator_write_reg(io, CAM_ACTUATOR_VCM_DAC_REG,
			cam_actuator_vcm_encode(dac), CAMERA_SENSOR_I2C_TYPE_WORD);

	if (vcm_force_raw >= 0)
		vcm_cur_dac = (int)((uint32_t)vcm_force_raw & CAM_ACTUATOR_VCM_DAC_MASK);
	else if (dac >= 0)
		vcm_cur_dac = dac;

	CAM_INFO(CAM_ACTUATOR,
		"ACT_DAC dac %d ctrl %d rc %d/%d sid 0x%x idx %d master %d",
		dac, ctrl, rc, rc2,
		io->cci_client ? io->cci_client->sid : 0,
		act_idx, act_master);
}

/*
 * The voice coil driver drops its output stage when it sees no traffic for a
 * while, which lets the lens relax back to its rest position even though the
 * position register still reads the programmed code.  Preview keeps the lens
 * in place only while autofocus is actively writing, so a converged position
 * decays within a second and the picture goes soft again.  Rewriting the last
 * code keeps the output stage alive.
 */
static void cam_actuator_vcm_refresh(struct work_struct *work)
{
	struct cam_actuator_ctrl_t *a_ctrl = vcm_refresh_ctrl;
	int code;

	if (!a_ctrl || !vcm_refresh_ms)
		return;

	mutex_lock(&(a_ctrl->actuator_mutex));
	if (vcm_ramp_pending) {
		vcm_cur_dac = vcm_ramp_dac;
		vcm_ramp_pending = false;
	}
	code = vcm_cur_dac;
	if (code >= 0) {
		vcm_refresh_cnt++;
		cam_actuator_write_reg(&a_ctrl->io_master_info,
			CAM_ACTUATOR_VCM_DAC_REG,
			cam_actuator_vcm_encode(code),
			CAMERA_SENSOR_I2C_TYPE_WORD);
	}
	mutex_unlock(&(a_ctrl->actuator_mutex));

	if (vcm_refresh_ctrl == a_ctrl && vcm_refresh_ms)
		schedule_delayed_work(&vcm_refresh_work,
			msecs_to_jiffies(vcm_refresh_ms));
}

static void cam_actuator_read_dac(struct camera_io_master *io)
{
	uint32_t dac = 0xdead, ctl = 0xdead;
	int rc, rc2;

	if (!io)
		return;

	rc = camera_io_dev_read(io, CAM_ACTUATOR_VCM_DAC_REG, &dac,
		CAMERA_SENSOR_I2C_TYPE_BYTE, CAMERA_SENSOR_I2C_TYPE_WORD);
	rc2 = camera_io_dev_read(io, 0x02, &ctl,
		CAMERA_SENSOR_I2C_TYPE_BYTE, CAMERA_SENSOR_I2C_TYPE_BYTE);
	CAM_INFO(CAM_ACTUATOR, "ACT_RD dac 0x%x (rc %d) code %d ctl 0x%x (rc %d)",
		dac, rc, cam_actuator_vcm_decode(dac), ctl, rc2);
}

static void cam_actuator_clear_vcm_pd(struct cam_actuator_ctrl_t *a_ctrl,
	struct i2c_settings_list *i2c_list)
{
	struct cam_sensor_i2c_reg_setting *reg_setting =
		&i2c_list->i2c_settings;
	uint32_t i;
	bool target = cam_actuator_vcm_is_target(a_ctrl);

	if (i2c_list->op_code != CAM_SENSOR_I2C_WRITE_RANDOM &&
		i2c_list->op_code != CAM_SENSOR_I2C_WRITE_SEQ &&
		i2c_list->op_code != CAM_SENSOR_I2C_WRITE_BURST)
		return;

	for (i = 0; i < reg_setting->size; i++) {
		uint32_t reg = reg_setting->reg_setting[i].reg_addr;

		if (target && vcm_fix_ctrl >= 0 && reg == 0x02) {
			reg_setting->reg_setting[i].reg_data =
				(uint32_t)vcm_fix_ctrl & 0xff;
			goto trace;
		}
		if (vcm_pd_clear && reg == 0x02 &&
			(reg_setting->reg_setting[i].reg_data & BIT(0))) {
			CAM_INFO(CAM_ACTUATOR,
				"VCM_PD masked ctrl 0x%x -> 0x%x",
				reg_setting->reg_setting[i].reg_data,
				reg_setting->reg_setting[i].reg_data & ~BIT(0));
			reg_setting->reg_setting[i].reg_data &= ~BIT(0);
		}

		if (reg != CAM_ACTUATOR_VCM_DAC_REG)
			goto trace;

		/*
		 * While a position is being held for bring-up the userspace
		 * autofocus stream must not reprogram the position, otherwise
		 * every frame overwrites the code under test.  The entry still
		 * reaches the i2c layer, so the held code has to be substituted
		 * instead of simply skipping the override below.
		 */
		if (target && vcm_hold &&
			reg_setting->data_type == CAMERA_SENSOR_I2C_TYPE_WORD) {
			if (vcm_cur_dac >= 0)
				reg_setting->reg_setting[i].reg_data =
					cam_actuator_vcm_encode(vcm_cur_dac);
			goto trace;
		}

		/*
		 * Autofocus writes a whole ramp of positions while it searches.
		 * The actuator only needs the final position: write the first
		 * step through, then coalesce the rest of the burst so the coil
		 * sees a single settle instead of a full-rate ping-pong that is
		 * both audible and slow to damp.
		 */
		if (target && vcm_ramp_us) {
			ktime_t now = ktime_get();
			if (now - vcm_ramp_ts < vcm_ramp_us * 1000) {
				vcm_ramp_dac = cam_actuator_vcm_decode(
					reg_setting->reg_setting[i].reg_data);
				vcm_ramp_pending = true;
				goto trace;
			}
			vcm_ramp_ts = now;
			vcm_ramp_pending = false;
		}

		if (target && vcm_force_raw >= 0 &&
			reg_setting->data_type == CAMERA_SENSOR_I2C_TYPE_WORD) {
			reg_setting->reg_setting[i].reg_data =
				(uint32_t)vcm_force_raw & 0xffff;
		} else if (target && vcm_force_dac >= 0 &&
			reg_setting->data_type == CAMERA_SENSOR_I2C_TYPE_WORD) {
			reg_setting->reg_setting[i].reg_data =
				cam_actuator_vcm_encode(vcm_force_dac);
		} else if (target && (vcm_map_en || vcm_dac_invert) &&
			reg_setting->data_type == CAMERA_SENSOR_I2C_TYPE_WORD) {
			int code = cam_actuator_vcm_decode(
				reg_setting->reg_setting[i].reg_data);

			code = cam_actuator_vcm_remap(code);
			if (vcm_dac_invert)
				code = CAM_ACTUATOR_VCM_DAC_MASK - code;
			reg_setting->reg_setting[i].reg_data =
				cam_actuator_vcm_encode(code);
		}
		vcm_cur_dac = cam_actuator_vcm_decode(
			reg_setting->reg_setting[i].reg_data);
		vcm_last_word = (int)reg_setting->reg_setting[i].reg_data;
trace:
		if (vcm_dbg)
			CAM_INFO(CAM_ACTUATOR, "VCM_SET addr 0x%x data 0x%x",
				reg, reg_setting->reg_setting[i].reg_data);
	}
}

static int32_t cam_actuator_i2c_modes_util(
	struct camera_io_master *io_master_info,
	struct cam_actuator_ctrl_t *a_ctrl,
	struct i2c_settings_list *i2c_list)
{
	int32_t rc = 0;
	uint32_t i, size;

	/* debug: drop every userspace write so the lens stays put */
	if (vcm_hold && cam_actuator_vcm_is_target(a_ctrl))
		return 0;

	cam_actuator_clear_vcm_pd(a_ctrl, i2c_list);

	if (i2c_list->op_code == CAM_SENSOR_I2C_WRITE_RANDOM) {
		rc = camera_io_dev_write(io_master_info,
			&(i2c_list->i2c_settings));
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed to random write I2C settings: %d",
				rc);
			return rc;
		}
	} else if (i2c_list->op_code == CAM_SENSOR_I2C_WRITE_SEQ) {
		rc = camera_io_dev_write_continuous(
			io_master_info,
			&(i2c_list->i2c_settings),
			0);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed to seq write I2C settings: %d",
				rc);
			return rc;
			}
	} else if (i2c_list->op_code == CAM_SENSOR_I2C_WRITE_BURST) {
		rc = camera_io_dev_write_continuous(
			io_master_info,
			&(i2c_list->i2c_settings),
			1);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed to burst write I2C settings: %d",
				rc);
			return rc;
		}
	} else if (i2c_list->op_code == CAM_SENSOR_I2C_POLL) {
		size = i2c_list->i2c_settings.size;
		for (i = 0; i < size; i++) {
			rc = camera_io_dev_poll(
			io_master_info,
			i2c_list->i2c_settings.reg_setting[i].reg_addr,
			i2c_list->i2c_settings.reg_setting[i].reg_data,
			i2c_list->i2c_settings.reg_setting[i].data_mask,
			i2c_list->i2c_settings.addr_type,
			i2c_list->i2c_settings.data_type,
			i2c_list->i2c_settings.reg_setting[i].delay);
			if (rc < 0) {
				CAM_ERR(CAM_ACTUATOR,
					"i2c poll apply setting Fail: %d", rc);
				return rc;
			}
		}
	}

	return rc;
}

int32_t cam_actuator_slaveInfo_pkt_parser(struct cam_actuator_ctrl_t *a_ctrl,
	uint32_t *cmd_buf, size_t len)
{
	int32_t rc = 0;
	struct cam_cmd_i2c_info *i2c_info;

	if (!a_ctrl || !cmd_buf || (len < sizeof(struct cam_cmd_i2c_info))) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	i2c_info = (struct cam_cmd_i2c_info *)cmd_buf;
	if (a_ctrl->io_master_info.master_type == CCI_MASTER) {
		a_ctrl->io_master_info.cci_client->cci_i2c_master =
			a_ctrl->cci_i2c_master;
		a_ctrl->io_master_info.cci_client->i2c_freq_mode =
			i2c_info->i2c_freq_mode;
		a_ctrl->io_master_info.cci_client->sid =
			i2c_info->slave_addr >> 1;
		CAM_DBG(CAM_ACTUATOR, "Slave addr: 0x%x Freq Mode: %d",
			i2c_info->slave_addr, i2c_info->i2c_freq_mode);
	} else if (a_ctrl->io_master_info.master_type == I2C_MASTER) {
		a_ctrl->io_master_info.client->addr = i2c_info->slave_addr;
		CAM_DBG(CAM_ACTUATOR, "Slave addr: 0x%x", i2c_info->slave_addr);
	} else {
		CAM_ERR(CAM_ACTUATOR, "Invalid Master type: %d",
			a_ctrl->io_master_info.master_type);
		 rc = -EINVAL;
	}

	return rc;
}

int32_t cam_actuator_apply_settings(struct cam_actuator_ctrl_t *a_ctrl,
	struct i2c_settings_array *i2c_set)
{
	struct i2c_settings_list *i2c_list;
	int32_t rc = 0;

	if (a_ctrl == NULL || i2c_set == NULL) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	if (i2c_set->is_settings_valid != 1) {
		CAM_ERR(CAM_ACTUATOR, " Invalid settings");
		return -EINVAL;
	}

	list_for_each_entry(i2c_list,
		&(i2c_set->list_head), list) {
		rc = cam_actuator_i2c_modes_util(
			&(a_ctrl->io_master_info),
			a_ctrl,
			i2c_list);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed to apply settings: %d",
				rc);
		} else {
			CAM_DBG(CAM_ACTUATOR,
				"Success:request ID: %d",
				i2c_set->request_id);
		}
	}

	return rc;
}

int32_t cam_actuator_apply_request(struct cam_req_mgr_apply_request *apply)
{
	int32_t rc = 0, request_id, del_req_id;
	struct cam_actuator_ctrl_t *a_ctrl = NULL;
	bool force_this;

	if (!apply) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Input Args");
		return -EINVAL;
	}

	a_ctrl = (struct cam_actuator_ctrl_t *)
		cam_get_device_priv(apply->dev_hdl);
	if (!a_ctrl) {
		CAM_ERR(CAM_ACTUATOR, "Device data is NULL");
		return -EINVAL;
	}
	request_id = apply->request_id % MAX_PER_FRAME_ARRAY;

	act_dbg_ctrl = a_ctrl;
	force_this = cam_actuator_vcm_is_target(a_ctrl);

	trace_cam_apply_req("Actuator", apply->request_id);

	CAM_DBG(CAM_ACTUATOR, "Request Id: %lld", apply->request_id);
	mutex_lock(&(a_ctrl->actuator_mutex));
	if (force_this && vcm_refresh_ms &&
		!delayed_work_pending(&vcm_refresh_work)) {
		vcm_refresh_ctrl = a_ctrl;
		schedule_delayed_work(&vcm_refresh_work,
			msecs_to_jiffies(vcm_refresh_ms));
	}
	if (force_this && vcm_dump) {
		int i;
		for (i = 0; i < 16; i++) {
			uint32_t val = 0xdead;
			int rrc = camera_io_dev_read(&a_ctrl->io_master_info,
				(uint32_t)i, &val,
				CAMERA_SENSOR_I2C_TYPE_BYTE,
				CAMERA_SENSOR_I2C_TYPE_BYTE);
			CAM_INFO(CAM_ACTUATOR, "ACT_DUMP r0x%02x = 0x%02x rc %d",
				i, val, rrc);
		}
		vcm_dump = 0;
	}
	if (force_this && vcm_rep_dac >= 0) {
		if (vcm_rep_ctrl >= 0)
			cam_actuator_write_reg(&a_ctrl->io_master_info, 0x02,
				(uint32_t)vcm_rep_ctrl & 0xff,
				CAMERA_SENSOR_I2C_TYPE_BYTE);
		cam_actuator_write_reg(&a_ctrl->io_master_info,
			CAM_ACTUATOR_VCM_DAC_REG,
			cam_actuator_vcm_encode(vcm_rep_dac),
			CAMERA_SENSOR_I2C_TYPE_WORD);
	}
	if (force_this && vcm_reg_addr >= 0) {
		rc = cam_actuator_write_reg(&a_ctrl->io_master_info,
			(uint32_t)vcm_reg_addr, (uint32_t)vcm_reg_val,
			vcm_reg_word ? CAMERA_SENSOR_I2C_TYPE_WORD :
			CAMERA_SENSOR_I2C_TYPE_BYTE);
		CAM_INFO(CAM_ACTUATOR, "ACT_WR addr 0x%x val 0x%x word %d rc %d",
			vcm_reg_addr, vcm_reg_val, vcm_reg_word, rc);
		vcm_reg_addr = -1;
		rc = 0;
	}
	if (force_this && vcm_rd_addr >= 0) {
		uint32_t val = 0xdead;
		int rrc = camera_io_dev_read(&a_ctrl->io_master_info,
			(uint32_t)vcm_rd_addr, &val,
			CAMERA_SENSOR_I2C_TYPE_BYTE,
			vcm_rd_word ? CAMERA_SENSOR_I2C_TYPE_WORD :
			CAMERA_SENSOR_I2C_TYPE_BYTE);
		CAM_INFO(CAM_ACTUATOR, "ACT_RR addr 0x%x val 0x%x rc %d",
			vcm_rd_addr, val, rrc);
		vcm_rd_addr = -1;
	}
	if (force_this && vcm_read >= 0) {
		cam_actuator_read_dac(&a_ctrl->io_master_info);
		vcm_read = -1;
	}
	if (force_this && vcm_hold) {
		if ((vcm_force_dac >= 0 || vcm_force_raw >= 0) &&
			(!vcm_dedup ||
			vcm_force_dac != vcm_last_dac ||
			vcm_force_raw != vcm_last_raw)) {
			cam_actuator_direct_dac(&a_ctrl->io_master_info,
				vcm_force_dac, vcm_ctrl);
			vcm_last_dac = vcm_force_dac;
			vcm_last_raw = vcm_force_raw;
		}
		goto release_mutex;
	}
	if (force_this && vcm_force_dac >= 0) {
		cam_actuator_direct_dac(&a_ctrl->io_master_info,
			vcm_force_dac, vcm_ctrl);
		goto release_mutex;
	}
	if ((apply->request_id ==
		a_ctrl->i2c_data.per_frame[request_id].request_id) &&
		(a_ctrl->i2c_data.per_frame[request_id].is_settings_valid)
		== 1) {
		rc = cam_actuator_apply_settings(a_ctrl,
			&a_ctrl->i2c_data.per_frame[request_id]);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed in applying the request: %lld\n",
				apply->request_id);
			goto release_mutex;
		}
	} else if (vcm_autohold && vcm_last_word >= 0) {
		vcm_autohold_cnt++;
		rc = cam_actuator_write_reg(&a_ctrl->io_master_info,
			CAM_ACTUATOR_VCM_DAC_REG, (uint32_t)vcm_last_word,
			CAMERA_SENSOR_I2C_TYPE_WORD);
		if (rc < 0)
			CAM_ERR(CAM_ACTUATOR,
				"Failed to hold position %d: %d\n",
				vcm_last_word, rc);
	}
	del_req_id = (request_id +
		MAX_PER_FRAME_ARRAY - MAX_SYSTEM_PIPELINE_DELAY) %
		MAX_PER_FRAME_ARRAY;

	if (apply->request_id >
		a_ctrl->i2c_data.per_frame[del_req_id].request_id) {
		a_ctrl->i2c_data.per_frame[del_req_id].request_id = 0;
		rc = delete_request(&a_ctrl->i2c_data.per_frame[del_req_id]);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Fail deleting the req: %d err: %d\n",
				del_req_id, rc);
			goto release_mutex;
		}
	} else {
		CAM_DBG(CAM_ACTUATOR, "No Valid Req to clean Up");
	}

release_mutex:
	mutex_unlock(&(a_ctrl->actuator_mutex));
	return rc;
}

int32_t cam_actuator_establish_link(
	struct cam_req_mgr_core_dev_link_setup *link)
{
	struct cam_actuator_ctrl_t *a_ctrl = NULL;

	if (!link) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	a_ctrl = (struct cam_actuator_ctrl_t *)
		cam_get_device_priv(link->dev_hdl);
	if (!a_ctrl) {
		CAM_ERR(CAM_ACTUATOR, "Device data is NULL");
		return -EINVAL;
	}

	mutex_lock(&(a_ctrl->actuator_mutex));
	if (link->link_enable) {
		a_ctrl->bridge_intf.link_hdl = link->link_hdl;
		a_ctrl->bridge_intf.crm_cb = link->crm_cb;
	} else {
		a_ctrl->bridge_intf.link_hdl = -1;
		a_ctrl->bridge_intf.crm_cb = NULL;
	}
	mutex_unlock(&(a_ctrl->actuator_mutex));

	return 0;
}

static void cam_actuator_update_req_mgr(
	struct cam_actuator_ctrl_t *a_ctrl,
	struct cam_packet *csl_packet)
{
	struct cam_req_mgr_add_request add_req;

	add_req.link_hdl = a_ctrl->bridge_intf.link_hdl;
	add_req.req_id = csl_packet->header.request_id;
	add_req.dev_hdl = a_ctrl->bridge_intf.device_hdl;
	add_req.skip_before_applying = 0;

	if (a_ctrl->bridge_intf.crm_cb &&
		a_ctrl->bridge_intf.crm_cb->add_req) {
		a_ctrl->bridge_intf.crm_cb->add_req(&add_req);
		CAM_DBG(CAM_ACTUATOR, "Request Id: %lld added to CRM",
			add_req.req_id);
	} else {
		CAM_ERR(CAM_ACTUATOR, "Can't add Request ID: %lld to CRM",
			csl_packet->header.request_id);
	}
}

int32_t cam_actuator_publish_dev_info(struct cam_req_mgr_device_info *info)
{
	if (!info) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	info->dev_id = CAM_REQ_MGR_DEVICE_ACTUATOR;
	strlcpy(info->name, CAM_ACTUATOR_NAME, sizeof(info->name));
	info->p_delay = 1;
	info->trigger = CAM_TRIGGER_POINT_SOF;

	return 0;
}

int32_t cam_actuator_i2c_pkt_parse(struct cam_actuator_ctrl_t *a_ctrl,
	void *arg)
{
	int32_t  rc = 0;
	int32_t  i = 0;
	uint32_t total_cmd_buf_in_bytes = 0;
	size_t   len_of_buff = 0;
	size_t   remain_len = 0;
	uint32_t *offset = NULL;
	uint32_t *cmd_buf = NULL;
	uintptr_t generic_ptr;
	uintptr_t generic_pkt_ptr;
	struct common_header      *cmm_hdr = NULL;
	struct cam_control        *ioctl_ctrl = NULL;
	struct cam_packet         *csl_packet = NULL;
	struct cam_config_dev_cmd config;
	struct i2c_data_settings  *i2c_data = NULL;
	struct i2c_settings_array *i2c_reg_settings = NULL;
	struct cam_cmd_buf_desc   *cmd_desc = NULL;
	struct cam_actuator_soc_private *soc_private = NULL;
	struct cam_sensor_power_ctrl_t  *power_info = NULL;

	if (!a_ctrl || !arg) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	soc_private =
		(struct cam_actuator_soc_private *)a_ctrl->soc_info.soc_private;

	power_info = &soc_private->power_info;

	ioctl_ctrl = (struct cam_control *)arg;
	if (copy_from_user(&config,
		u64_to_user_ptr(ioctl_ctrl->handle),
		sizeof(config)))
		return -EFAULT;
	rc = cam_mem_get_cpu_buf(config.packet_handle,
		&generic_pkt_ptr, &len_of_buff);
	if (rc < 0) {
		CAM_ERR(CAM_ACTUATOR, "Error in converting command Handle %d",
			rc);
		return rc;
	}

	remain_len = len_of_buff;
	if ((sizeof(struct cam_packet) > len_of_buff) ||
		((size_t)config.offset >= len_of_buff -
		sizeof(struct cam_packet))) {
		CAM_ERR(CAM_ACTUATOR,
			"Inval cam_packet strut size: %zu, len_of_buff: %zu",
			 sizeof(struct cam_packet), len_of_buff);
		rc = -EINVAL;
		goto end;
	}

	remain_len -= (size_t)config.offset;
	csl_packet = (struct cam_packet *)
			(generic_pkt_ptr + (uint32_t)config.offset);

	if (cam_packet_util_validate_packet(csl_packet,
		remain_len)) {
		CAM_ERR(CAM_ACTUATOR, "Invalid packet params");
		rc = -EINVAL;
		goto end;
	}

	CAM_DBG(CAM_ACTUATOR, "Pkt opcode: %d",	csl_packet->header.op_code);

	if ((csl_packet->header.op_code & 0xFFFFFF) !=
		CAM_ACTUATOR_PACKET_OPCODE_INIT &&
		csl_packet->header.request_id <= a_ctrl->last_flush_req
		&& a_ctrl->last_flush_req != 0) {
		CAM_DBG(CAM_ACTUATOR,
			"reject request %lld, last request to flush %lld",
			csl_packet->header.request_id, a_ctrl->last_flush_req);
		rc = -EINVAL;
		goto end;
	}

	if (csl_packet->header.request_id > a_ctrl->last_flush_req)
		a_ctrl->last_flush_req = 0;

	switch (csl_packet->header.op_code & 0xFFFFFF) {
	case CAM_ACTUATOR_PACKET_OPCODE_INIT:
		offset = (uint32_t *)&csl_packet->payload;
		offset += (csl_packet->cmd_buf_offset / sizeof(uint32_t));
		cmd_desc = (struct cam_cmd_buf_desc *)(offset);

		/* Loop through multiple command buffers */
		for (i = 0; i < csl_packet->num_cmd_buf; i++) {
			total_cmd_buf_in_bytes = cmd_desc[i].length;
			if (!total_cmd_buf_in_bytes)
				continue;
			rc = cam_mem_get_cpu_buf(cmd_desc[i].mem_handle,
					&generic_ptr, &len_of_buff);
			if (rc < 0) {
				CAM_ERR(CAM_ACTUATOR, "Failed to get cpu buf");
				goto end;
			}
			cmd_buf = (uint32_t *)generic_ptr;
			if (!cmd_buf) {
				CAM_ERR(CAM_ACTUATOR, "invalid cmd buf");
				rc = -EINVAL;
				goto end;
			}
			if ((len_of_buff < sizeof(struct common_header)) ||
				(cmd_desc[i].offset > (len_of_buff -
				sizeof(struct common_header)))) {
				CAM_ERR(CAM_ACTUATOR,
					"Invalid length for sensor cmd");
				rc = -EINVAL;
				goto end;
			}
			remain_len = len_of_buff - cmd_desc[i].offset;
			cmd_buf += cmd_desc[i].offset / sizeof(uint32_t);
			cmm_hdr = (struct common_header *)cmd_buf;

			switch (cmm_hdr->cmd_type) {
			case CAMERA_SENSOR_CMD_TYPE_I2C_INFO:
				CAM_DBG(CAM_ACTUATOR,
					"Received slave info buffer");
				rc = cam_actuator_slaveInfo_pkt_parser(
					a_ctrl, cmd_buf, remain_len);
				if (rc < 0) {
					CAM_ERR(CAM_ACTUATOR,
					"Failed to parse slave info: %d", rc);
					goto end;
				}
				break;
			case CAMERA_SENSOR_CMD_TYPE_PWR_UP:
			case CAMERA_SENSOR_CMD_TYPE_PWR_DOWN:
				CAM_DBG(CAM_ACTUATOR,
					"Received power settings buffer");
				rc = cam_sensor_update_power_settings(
					cmd_buf,
					total_cmd_buf_in_bytes,
					power_info, remain_len);
				if (rc) {
					CAM_ERR(CAM_ACTUATOR,
					"Failed:parse power settings: %d",
					rc);
					goto end;
				}
				break;
			default:
				CAM_DBG(CAM_ACTUATOR,
					"Received initSettings buffer");
				i2c_data = &(a_ctrl->i2c_data);
				i2c_reg_settings =
					&i2c_data->init_settings;

				i2c_reg_settings->request_id = 0;
				i2c_reg_settings->is_settings_valid = 1;
				rc = cam_sensor_i2c_command_parser(
					&a_ctrl->io_master_info,
					i2c_reg_settings,
					&cmd_desc[i], 1, NULL);
				if (rc < 0) {
					CAM_ERR(CAM_ACTUATOR,
					"Failed:parse init settings: %d",
					rc);
					goto end;
				}
				break;
			}
			cam_mem_put_cpu_buf(cmd_desc[i].mem_handle);
		}

		if (a_ctrl->cam_act_state == CAM_ACTUATOR_ACQUIRE) {
			rc = cam_actuator_power_up(a_ctrl);
			if (rc < 0) {
				CAM_ERR(CAM_ACTUATOR,
					" Actuator Power up failed");
				goto end;
			}
			a_ctrl->cam_act_state = CAM_ACTUATOR_CONFIG;
		}

		rc = cam_actuator_apply_settings(a_ctrl,
			&a_ctrl->i2c_data.init_settings);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR, "Cannot apply Init settings");
			goto end;
		}

		/* Delete the request even if the apply is failed */
		rc = delete_request(&a_ctrl->i2c_data.init_settings);
		if (rc < 0) {
			CAM_WARN(CAM_ACTUATOR,
				"Fail in deleting the Init settings");
			rc = 0;
		}
		break;
	case CAM_ACTUATOR_PACKET_AUTO_MOVE_LENS:
		if (a_ctrl->cam_act_state < CAM_ACTUATOR_CONFIG) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
				"Not in right state to move lens: %d",
				a_ctrl->cam_act_state);
			goto end;
		}
		a_ctrl->setting_apply_state = ACT_APPLY_SETTINGS_NOW;

		i2c_data = &(a_ctrl->i2c_data);
		i2c_reg_settings = &i2c_data->init_settings;

		i2c_data->init_settings.request_id =
			csl_packet->header.request_id;
		i2c_reg_settings->is_settings_valid = 1;
		offset = (uint32_t *)&csl_packet->payload;
		offset += csl_packet->cmd_buf_offset / sizeof(uint32_t);
		cmd_desc = (struct cam_cmd_buf_desc *)(offset);
		rc = cam_sensor_i2c_command_parser(
			&a_ctrl->io_master_info,
			i2c_reg_settings,
			cmd_desc, 1, NULL);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Auto move lens parsing failed: %d", rc);
			goto end;
		}
		cam_actuator_update_req_mgr(a_ctrl, csl_packet);
		break;
	case CAM_ACTUATOR_PACKET_MANUAL_MOVE_LENS:
		if (a_ctrl->cam_act_state < CAM_ACTUATOR_CONFIG) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
				"Not in right state to move lens: %d",
				a_ctrl->cam_act_state);
			goto end;
		}

		a_ctrl->setting_apply_state = ACT_APPLY_SETTINGS_LATER;
		i2c_data = &(a_ctrl->i2c_data);
		i2c_reg_settings = &i2c_data->per_frame[
			csl_packet->header.request_id % MAX_PER_FRAME_ARRAY];

		 i2c_reg_settings->request_id =
			csl_packet->header.request_id;
		i2c_reg_settings->is_settings_valid = 1;
		offset = (uint32_t *)&csl_packet->payload;
		offset += csl_packet->cmd_buf_offset / sizeof(uint32_t);
		cmd_desc = (struct cam_cmd_buf_desc *)(offset);
		rc = cam_sensor_i2c_command_parser(
			&a_ctrl->io_master_info,
			i2c_reg_settings,
			cmd_desc, 1, NULL);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Manual move lens parsing failed: %d", rc);
			goto end;
		}

		cam_actuator_update_req_mgr(a_ctrl, csl_packet);
		break;
	case CAM_PKT_NOP_OPCODE:
		if (a_ctrl->cam_act_state < CAM_ACTUATOR_CONFIG) {
			CAM_WARN(CAM_ACTUATOR,
				"Received NOP packets in invalid state: %d",
				a_ctrl->cam_act_state);
			rc = -EINVAL;
			goto end;
		}
		cam_actuator_update_req_mgr(a_ctrl, csl_packet);
		break;
	case CAM_ACTUATOR_PACKET_OPCODE_READ: {
		struct cam_buf_io_cfg *io_cfg;
		struct i2c_settings_array i2c_read_settings;

		if (a_ctrl->cam_act_state < CAM_ACTUATOR_CONFIG) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
				"Not in right state to read actuator: %d",
				a_ctrl->cam_act_state);
			goto end;
		}
		CAM_DBG(CAM_ACTUATOR, "number of I/O configs: %d:",
			csl_packet->num_io_configs);
		if (csl_packet->num_io_configs == 0) {
			CAM_ERR(CAM_ACTUATOR, "No I/O configs to process");
			rc = -EINVAL;
			goto end;
		}

		INIT_LIST_HEAD(&(i2c_read_settings.list_head));

		io_cfg = (struct cam_buf_io_cfg *) ((uint8_t *)
			&csl_packet->payload +
			csl_packet->io_configs_offset);

		if (io_cfg == NULL) {
			CAM_ERR(CAM_ACTUATOR, "I/O config is invalid(NULL)");
			rc = -EINVAL;
			goto end;
		}

		offset = (uint32_t *)&csl_packet->payload;
		offset += (csl_packet->cmd_buf_offset / sizeof(uint32_t));
		cmd_desc = (struct cam_cmd_buf_desc *)(offset);
		i2c_read_settings.is_settings_valid = 1;
		i2c_read_settings.request_id = 0;
		rc = cam_sensor_i2c_command_parser(&a_ctrl->io_master_info,
			&i2c_read_settings,
			cmd_desc, 1, io_cfg);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"actuator read pkt parsing failed: %d", rc);
			goto end;
		}

		rc = cam_sensor_i2c_read_data(
			&i2c_read_settings,
			&a_ctrl->io_master_info);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR, "cannot read data, rc:%d", rc);
			delete_request(&i2c_read_settings);
			goto end;
		}

		rc = delete_request(&i2c_read_settings);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR,
				"Failed in deleting the read settings");
			goto end;
		}
		break;
		}
	default:
		CAM_ERR(CAM_ACTUATOR, "Wrong Opcode: %d",
			csl_packet->header.op_code & 0xFFFFFF);
		rc = -EINVAL;
		goto end;
	}

end:
	cam_mem_put_cpu_buf(config.packet_handle);
	return rc;
}

void cam_actuator_shutdown(struct cam_actuator_ctrl_t *a_ctrl)
{
	int rc = 0;
	struct cam_actuator_soc_private  *soc_private =
		(struct cam_actuator_soc_private *)a_ctrl->soc_info.soc_private;
	struct cam_sensor_power_ctrl_t *power_info =
		&soc_private->power_info;

	if (a_ctrl->cam_act_state == CAM_ACTUATOR_INIT)
		return;

	if (a_ctrl->cam_act_state >= CAM_ACTUATOR_CONFIG) {
		rc = cam_actuator_power_down(a_ctrl);
		if (rc < 0)
			CAM_ERR(CAM_ACTUATOR, "Actuator Power down failed");
		a_ctrl->cam_act_state = CAM_ACTUATOR_ACQUIRE;
	}

	if (a_ctrl->cam_act_state >= CAM_ACTUATOR_ACQUIRE) {
		rc = cam_destroy_device_hdl(a_ctrl->bridge_intf.device_hdl);
		if (rc < 0)
			CAM_ERR(CAM_ACTUATOR, "destroying  dhdl failed");
		a_ctrl->bridge_intf.device_hdl = -1;
		a_ctrl->bridge_intf.link_hdl = -1;
		a_ctrl->bridge_intf.session_hdl = -1;
	}

	kfree(power_info->power_setting);
	kfree(power_info->power_down_setting);
	power_info->power_setting = NULL;
	power_info->power_down_setting = NULL;
	power_info->power_setting_size = 0;
	power_info->power_down_setting_size = 0;

	a_ctrl->cam_act_state = CAM_ACTUATOR_INIT;
}

int32_t cam_actuator_driver_cmd(struct cam_actuator_ctrl_t *a_ctrl,
	void *arg)
{
	int rc = 0;
	struct cam_control *cmd = (struct cam_control *)arg;
	struct cam_actuator_soc_private *soc_private = NULL;
	struct cam_sensor_power_ctrl_t  *power_info = NULL;

	if (!a_ctrl || !cmd) {
		CAM_ERR(CAM_ACTUATOR, "Invalid Args");
		return -EINVAL;
	}

	soc_private =
		(struct cam_actuator_soc_private *)a_ctrl->soc_info.soc_private;

	power_info = &soc_private->power_info;

	if (cmd->handle_type != CAM_HANDLE_USER_POINTER) {
		CAM_ERR(CAM_ACTUATOR, "Invalid handle type: %d",
			cmd->handle_type);
		return -EINVAL;
	}

	CAM_DBG(CAM_ACTUATOR, "Opcode to Actuator: %d", cmd->op_code);

	mutex_lock(&(a_ctrl->actuator_mutex));
	switch (cmd->op_code) {
	case CAM_ACQUIRE_DEV: {
		struct cam_sensor_acquire_dev actuator_acq_dev;
		struct cam_create_dev_hdl bridge_params;

		if (a_ctrl->bridge_intf.device_hdl != -1) {
			CAM_ERR(CAM_ACTUATOR, "Device is already acquired");
			rc = -EINVAL;
			goto release_mutex;
		}
		rc = copy_from_user(&actuator_acq_dev,
			u64_to_user_ptr(cmd->handle),
			sizeof(actuator_acq_dev));
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR, "Failed Copying from user\n");
			goto release_mutex;
		}

		bridge_params.session_hdl = actuator_acq_dev.session_handle;
		bridge_params.ops = &a_ctrl->bridge_intf.ops;
		bridge_params.v4l2_sub_dev_flag = 0;
		bridge_params.media_entity_flag = 0;
		bridge_params.priv = a_ctrl;
		bridge_params.dev_id = CAM_ACTUATOR;

		actuator_acq_dev.device_handle =
			cam_create_device_hdl(&bridge_params);
		if (actuator_acq_dev.device_handle <= 0) {
			rc = -EFAULT;
			CAM_ERR(CAM_ACTUATOR, "Can not create device handle");
			goto release_mutex;
		}
		a_ctrl->bridge_intf.device_hdl = actuator_acq_dev.device_handle;
		a_ctrl->bridge_intf.session_hdl =
			actuator_acq_dev.session_handle;

		CAM_DBG(CAM_ACTUATOR, "Device Handle: %d",
			actuator_acq_dev.device_handle);
		if (copy_to_user(u64_to_user_ptr(cmd->handle),
			&actuator_acq_dev,
			sizeof(struct cam_sensor_acquire_dev))) {
			CAM_ERR(CAM_ACTUATOR, "Failed Copy to User");
			rc = -EFAULT;
			goto release_mutex;
		}

		a_ctrl->cam_act_state = CAM_ACTUATOR_ACQUIRE;
	}
		break;
	case CAM_RELEASE_DEV: {
		if (a_ctrl->cam_act_state == CAM_ACTUATOR_START) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
				"Cant release actuator: in start state");
			goto release_mutex;
		}

		if (a_ctrl->cam_act_state == CAM_ACTUATOR_CONFIG) {
			rc = cam_actuator_power_down(a_ctrl);
			if (rc < 0) {
				CAM_ERR(CAM_ACTUATOR,
					"Actuator Power down failed");
				goto release_mutex;
			}
		}

		if (a_ctrl->bridge_intf.device_hdl == -1) {
			CAM_ERR(CAM_ACTUATOR, "link hdl: %d device hdl: %d",
				a_ctrl->bridge_intf.device_hdl,
				a_ctrl->bridge_intf.link_hdl);
			rc = -EINVAL;
			goto release_mutex;
		}

		if (a_ctrl->bridge_intf.link_hdl != -1) {
			CAM_ERR(CAM_ACTUATOR,
				"Device [%d] still active on link 0x%x",
				a_ctrl->cam_act_state,
				a_ctrl->bridge_intf.link_hdl);
			rc = -EAGAIN;
			goto release_mutex;
		}

		rc = cam_destroy_device_hdl(a_ctrl->bridge_intf.device_hdl);
		if (rc < 0)
			CAM_ERR(CAM_ACTUATOR, "destroying the device hdl");
		a_ctrl->bridge_intf.device_hdl = -1;
		a_ctrl->bridge_intf.link_hdl = -1;
		a_ctrl->bridge_intf.session_hdl = -1;
		a_ctrl->cam_act_state = CAM_ACTUATOR_INIT;
		a_ctrl->last_flush_req = 0;
		kfree(power_info->power_setting);
		kfree(power_info->power_down_setting);
		power_info->power_setting = NULL;
		power_info->power_down_setting = NULL;
		power_info->power_down_setting_size = 0;
		power_info->power_setting_size = 0;
	}
		break;
	case CAM_QUERY_CAP: {
		struct cam_actuator_query_cap actuator_cap = {0};

		actuator_cap.slot_info = a_ctrl->soc_info.index;
		if (copy_to_user(u64_to_user_ptr(cmd->handle),
			&actuator_cap,
			sizeof(struct cam_actuator_query_cap))) {
			CAM_ERR(CAM_ACTUATOR, "Failed Copy to User");
			rc = -EFAULT;
			goto release_mutex;
		}
	}
		break;
	case CAM_START_DEV: {
		if (a_ctrl->cam_act_state != CAM_ACTUATOR_CONFIG) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
			"Not in right state to start : %d",
			a_ctrl->cam_act_state);
			goto release_mutex;
		}
		a_ctrl->cam_act_state = CAM_ACTUATOR_START;
		a_ctrl->last_flush_req = 0;
	}
		break;
	case CAM_STOP_DEV: {
		struct i2c_settings_array *i2c_set = NULL;
		int i;

		if (a_ctrl->cam_act_state != CAM_ACTUATOR_START) {
			rc = -EINVAL;
			CAM_WARN(CAM_ACTUATOR,
			"Not in right state to stop : %d",
			a_ctrl->cam_act_state);
			goto release_mutex;
		}

		for (i = 0; i < MAX_PER_FRAME_ARRAY; i++) {
			i2c_set = &(a_ctrl->i2c_data.per_frame[i]);

			if (i2c_set->is_settings_valid == 1) {
				rc = delete_request(i2c_set);
				if (rc < 0)
					CAM_ERR(CAM_SENSOR,
						"delete request: %lld rc: %d",
						i2c_set->request_id, rc);
			}
		}
		a_ctrl->last_flush_req = 0;
		a_ctrl->cam_act_state = CAM_ACTUATOR_CONFIG;
	}
		break;
	case CAM_CONFIG_DEV: {
		a_ctrl->setting_apply_state =
			ACT_APPLY_SETTINGS_LATER;
		rc = cam_actuator_i2c_pkt_parse(a_ctrl, arg);
		if (rc < 0) {
			CAM_ERR(CAM_ACTUATOR, "Failed in actuator Parsing");
			goto release_mutex;
		}

		if (a_ctrl->setting_apply_state ==
			ACT_APPLY_SETTINGS_NOW) {
			rc = cam_actuator_apply_settings(a_ctrl,
				&a_ctrl->i2c_data.init_settings);
			if ((rc == -EAGAIN) &&
			(a_ctrl->io_master_info.master_type == CCI_MASTER)) {
				CAM_WARN(CAM_ACTUATOR,
					"CCI HW is in resetting mode:: Reapplying Init settings");
				usleep_range(1000, 1010);
				rc = cam_actuator_apply_settings(a_ctrl,
					&a_ctrl->i2c_data.init_settings);
			}

			if (rc < 0)
				CAM_ERR(CAM_ACTUATOR,
					"Failed to apply Init settings: rc = %d",
					rc);
			/* Delete the request even if the apply is failed */
			rc = delete_request(&a_ctrl->i2c_data.init_settings);
			if (rc < 0) {
				CAM_ERR(CAM_ACTUATOR,
					"Failed in Deleting the Init Pkt: %d",
					rc);
				goto release_mutex;
			}
		}
	}
		break;
	default:
		CAM_ERR(CAM_ACTUATOR, "Invalid Opcode %d", cmd->op_code);
	}

release_mutex:
	mutex_unlock(&(a_ctrl->actuator_mutex));

	return rc;
}

int32_t cam_actuator_flush_request(struct cam_req_mgr_flush_request *flush_req)
{
	int32_t rc = 0, i;
	uint32_t cancel_req_id_found = 0;
	struct cam_actuator_ctrl_t *a_ctrl = NULL;
	struct i2c_settings_array *i2c_set = NULL;

	if (!flush_req)
		return -EINVAL;

	a_ctrl = (struct cam_actuator_ctrl_t *)
		cam_get_device_priv(flush_req->dev_hdl);
	if (!a_ctrl) {
		CAM_ERR(CAM_ACTUATOR, "Device data is NULL");
		return -EINVAL;
	}

	if (a_ctrl->i2c_data.per_frame == NULL) {
		CAM_ERR(CAM_ACTUATOR, "i2c frame data is NULL");
		return -EINVAL;
	}

	mutex_lock(&(a_ctrl->actuator_mutex));
	if (flush_req->type == CAM_REQ_MGR_FLUSH_TYPE_ALL) {
		a_ctrl->last_flush_req = flush_req->req_id;
		CAM_DBG(CAM_ACTUATOR, "last reqest to flush is %lld",
			flush_req->req_id);
	}

	for (i = 0; i < MAX_PER_FRAME_ARRAY; i++) {
		i2c_set = &(a_ctrl->i2c_data.per_frame[i]);

		if ((flush_req->type == CAM_REQ_MGR_FLUSH_TYPE_CANCEL_REQ)
				&& (i2c_set->request_id != flush_req->req_id))
			continue;

		if (i2c_set->is_settings_valid == 1) {
			rc = delete_request(i2c_set);
			if (rc < 0)
				CAM_ERR(CAM_ACTUATOR,
					"delete request: %lld rc: %d",
					i2c_set->request_id, rc);

			if (flush_req->type ==
				CAM_REQ_MGR_FLUSH_TYPE_CANCEL_REQ) {
				cancel_req_id_found = 1;
				break;
			}
		}
	}

	if (flush_req->type == CAM_REQ_MGR_FLUSH_TYPE_CANCEL_REQ &&
		!cancel_req_id_found)
		CAM_DBG(CAM_ACTUATOR,
			"Flush request id:%lld not found in the pending list",
			flush_req->req_id);
	mutex_unlock(&(a_ctrl->actuator_mutex));
	return rc;
}
