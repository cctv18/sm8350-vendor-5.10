---
name: gki-baseline-upgrade
description: MTP8350（SM8350 LahainaP，Android 11 vendor）从 5.4 工厂基线升级到 GKI 2.0 各版本（5.10/5.15/6.1/6.6/6.12/6.18）的驱动与板级适配方法：显示、相机、USB、蓝牙、WiFi、RTC、时钟/SMMU/存储 provider，源码组织、ABI/vermagic、打包刷写与实机验证；供其他机型和其他 GKI 版本逐步补充。
---

# GKI 基线升级手册（MTP8350 / Lahaina）

本手册记录把已在工厂 5.4 基线验证过的 Qualcomm vendor 驱动迁移到 GKI 2.0 新内核时，
实际踩过并修好的问题。每条包含根因、最小修法、验证判据。新版本先按第 2 节流程建立
可复现构建，再按子系统逐项移植；不要先改驱动再补构建。

## 1. 适用范围与源码布局

- 目标机型：MTP8350 / SM8350 LahainaP，Android 11 userspace，vendor 分区只读（dm-verity）。
- 已验证主线：android13-5.10（5.10.272），display/camera/USB/BT/WiFi/RTC 全部实机通过。
- 参考源（只读）：
  - 工厂 5.4 BSP：`BSP/LA.UM.9.14.r1/LINUX/android/vendor/qcom/proprietary`
  - 相机 BSP：`BSP-8650/CAMERA.LA.4.0/buildpath0/...`
  - QRD8350 ROM dump：`qti-lahaina`（含 vendor/lib64、vendor_boot、dtbo、kallsyms）
  - CodeLinaro ACK：`kernel/common` 各 `androidNN-x.y` 分支 + `vendor/opensource/*`
- 交付仓库（两仓、同分支名）：
  - `kernel.git`：ACK 历史 + 每分支一个 `arm64: configs: add MTP8350 GKI defconfig`，
    5.10 另有驱动修复提交。
  - `vendor`：共享 vendor 树（audio-kernel、camera-kernel、display-r5、datarmnet、
    securemsm、qcacld-3.0、qca-wifi-host-cmn、fw-api、techpack）+ `device-tree` +
    `gki/<branch>/`（按 release 的 glue/provider 子集）。
- 构建时才把两仓链接进一个一次性内核工作树；交付树本身不互相 link。

## 2. 构建与 ABI 基线（先做这一节）

### 2.1 工具链与配置
- 5.10：clang-r450784e；5.15/6.1：clang-r487747c 或对应 ACK 版本；6.6：clang-r510928；
  6.12：clang-r536225；6.18：clang-r596125。版本不对会先死在 UAPI/宏，不是驱动问题。
- 统一命令形状：
  ```sh
  make O=$OUT ARCH=arm64 LLVM=1 LLVM_IAS=1 \
       CROSS_COMPILE=aarch64-linux-gnu- \
       KCFLAGS=-D__ANDROID_COMMON_KERNEL__ \
       mtp8350_gki_defconfig
  make O=$OUT ... -j$(nproc) Image
  ```
  GKI 6.x 的 defconfig 已带 `CONFIG_LOCALVERSION="-4k"`，必须 4K 页；vendor 模块按同一
  `.config` 构建，否则 vermagic 不匹配。
- 5.10 必须把 release 钉到已验证 KMI：
  - `.scmversion` 写入 `-android13-4-g99bdea910c93`（对应 p467 模块集），
    `make kernelrelease` 必须精确返回 `5.10.272-android13-4-g99bdea910c93`。
  - 不要用 `LOCALVERSION_AUTO` 让 git 描述漂移；否则设备上 129 个预编译模块全部拒绝加载。

### 2.2 模块 ABI 复核
- 只比 `Module.symvers` 会漏掉“兄弟模块之间互相导出”的符号；用
  `tools/check_abi_union.py`：
  - 输入：内核 `Module.symvers` + 全部 vendor `.ko` 的导出符号与 CRC；
  - 输出：`modules/bad_modules/missing_symbols/crc_mismatches`，必须全 0；
  - 允许的重复导出（如 `msm_pinctrl_probe`）单独记录，不当作失败。
- vendor 模块必须在同一 `KERNEL_OUT`、同一编译器下构建；strip 后再放进 vendor 镜像。
- 模块版本字符串（`modinfo vermagic`）与 `uname -r` 必须逐字符一致。

### 2.3 设备树
- 5.10 用工厂 `vendor_boot` 的 DTB（index 2）+ 工厂 DTBO，不要用 GKI 自带 lahaina DTB：
  工厂 DTB 的 apps-smmu 是 `qcom,qsmmu-v500`，GKI 的是 `qcom,smmu-v500`，后者会 900E。
- 5.4 的 vendor DTBO 保留：PM8008、相机 sensor/EEPROM/actuator、flash、USB 角色都依赖它。
- 新内核需要新增的属性优先加在 overlay，不要改工厂 DTB 原始字节；每版记录 DTB/DTBO
  sha256 与索引。

## 3. 启动链、刷写与回滚

- 正常刷写：EPM 保持 `usbDevicePower=1`，`devicePower 0→1` + `pshold` + `start`，
  按住 VolUp 进 BDS/EBL，等 `Launching fastboot` 后用 64 位 platform-tools fastboot。
  先切 USB 供电再进 BDS 会错过枚举窗口。
- 备用：`adb root` 后 `dd` 写 `boot_a`/`vendor_boot_a`，写完回读 sha256；分区均为 96 MiB。
  每次刷写前备份原分区到工作目录。
- boot 头：header v3、`--os_version 11.0.0 --os_patch_level 2021-04`；`Image` 放
  `arch/arm64/boot/Image`，ramdisk 用工厂 boot 的 ramdisk，cmdline 留空。
- 禁止 `fastboot -w`；不要写 vendor/userdata；测试失败先回滚三件套（boot/vendor_boot/dtbo）
  并 `erase misc`。
- 冷启动验收脚本：UART shell 与 ADB 应在 ~70 s 内同时恢复；记录 `sys.boot_completed`、
  `sys.usb.state`、`uname -r`、WiFi IP、BT 状态、电池 USB powered。

## 4. 时钟、pinctrl、SMMU、存储等 provider

### 4.1 GCC 时钟 ID 必须用 vendor 头
- 现象：UFS HCE 超时、kgsl-smmu 报 `Couldn't enable clock #1`。
- 根因：上游 `qcom,gcc-sm8350.h` 与 vendor `qcom,gcc-lahaina.h` 名称集合相同但编号不同；
  5.4 DTB 使用 vendor 编号。
- 修法：`clk/gcc-sm8350.c` 改 include vendor `qcom,gcc-lahaina.h`，重编 `mtp8350-gcc.ko`。

### 4.2 pinctrl 重复导出
- 现象：userspace insmod 报 `duplicate symbol msm_gpio_get_pin_address`，随后 bootloop。
- 修法：只保留 `pinctrl_lahaina.ko`，从 `modules.load` 移除 `mtp8350-tlmm.ko`，并把
  `modules.dep` 的依赖改到 lahaina；两者导出符号 CRC 一致，可互换。

### 4.3 qseecom 内存 phandle
- 5.10 qseecom 要求在 `qcom,qseecom` 节点上有 `qseecom_mem` / `qseecom_ta_mem` 命名
  phandle；5.4 DTB 把它们放在 ION heap 节点上。用 DT overlay 补 phandle，否则 keymaster/
  gatekeeper 崩、/data 无法解密、卡 logo。

### 4.4 SMMU / IOMMU
- 5.10 camera/display 会重复把同一 SMMU handle 加入 domain，触发 `already got handle`；
  在 `arm-smmu` 的 attach 路径做 handle 去重，保留引用计数。
- secure domain 在 5.10 可能拿不到 `iommu_get_domain_for_dev`；display 的 secure SMMU
  要允许 `domain_attached=false` 继续 component_add，否则 msm_drm probe 失败。
- 工厂 bootloader 已映射 splash region；`msm_smmu_premap_splash()` 先查
  `iommu_iova_to_phys == dest`，已映射则不重复 map。

### 4.5 UFS / storage
- UFS HCE 失败优先查 GCC 时钟 ID（4.1）与 UFS PHY `phy_calibrate`；5.10 需要显式调用
  PHY calibrate 才能过 HCE。
- 新版本 provider 子集至少包含：clk、rpmh、pmic(regulator/rtc/typec)、pinctrl、geni、
  phy、storage(ufs/smmu/ice)、pil、glink、smem/smp2p、tsens、usb。

## 5. 显示（display-r5 / drm-msm）

### 5.1 dp_drm：bridge detach/deinit 后释放
- 文件：`msm/dp/dp_drm.c`
- 修法：新增 `dp_drm_bridge_detach()`；`dp_drm_bridge_init()` 失败路径在
  `goto error_free_bridge` 前 detach；`dp_drm_bridge_deinit()` 遍历 `priv->bridges[]`
  删除本 bridge 并清 `bridge->dev/encoder`。
- 要点：`drm_encoder_cleanup()` 会沿 chain dereference 已释放对象，必须先 detach 再 free。

### 5.2 dp_pll_5nm：clock provider 注册 6 cell
- 文件：`msm/dp/dp_pll_5nm.c`
- 修法：`DP_PLL_PROVIDER_CLKS 6`、`DP_PLL_VCO_DIV_CLK_INDEX 5`；`clk_data->clks =
  kcalloc(6,...)`、`clk_num=6`；`clks[5] = clks[1]` 暴露 VCO divider。
- 要点：Lahaina 设备树使用 6-cell PLL clock layout，5-cell 会报 clock mismatch。

### 5.3 dp_power：XO clock fallback
- 文件：`msm/dp/dp_power.c`
- 修法：`clk_get(dev,"rpmh_cxo_clk")` 失败时 fallback `clk_get(dev,"bi_tcxo")`；
  失败仅 warn 不 fail；所有早退路径 `clk_put` 并将指针置 NULL。

### 5.4 dsi_display：bit clock 空指针防护
- 文件：`msm/dsi/dsi_display.c`
- 修法：`_dsi_display_populate_bit_clks()` 增加 `!rates || !front_porches ||
  !pixel_clks_khz` 判断；`dsi_display_mode_dyn_clk_cpy()` 增加 `count==0` 返回 0、
  `!rates` 返回 -EINVAL。

### 5.5 dsi_panel：count_u32_elems 返回类型与 dyn-clk fallback
- 文件：`msm/dsi/dsi_panel.c`
- 修法：`rc = utils->count_u32_elems(...)`（返回 int）；校验 `1..100`；`dyn_clk_list`
  alloc 前判 `count`；`dyn_clk_caps` 支持时先 `dyn_clk_list(mode,utils)`，失败用
  `panel_utils`（data=utils_data）重试；error 分支把 rates/front_porches/pixel_clks_khz
  置 NULL 防 double free。

### 5.6 dsi_pll_5nm：52-cell 完整时钟树
- 文件：`msm/dsi/dsi_pll_5nm.c`
- 修法：用 `dsi_pll_clk_names[]` 52 项数组替换旧 4-clock 结构；`dsi_pll_clk_is_pixel()`
  区分 pixel/byte；`devm_kcalloc` 分配 clks/init；index 0/1 分段 first/last 注册；
  逐项填充 `clk_data->clks[i]`。

### 5.7 msm_drv：atomic shutdown 判空
- 文件：`msm/msm_drv.c`
- 修法：`drm_atomic_helper_shutdown(dev)` 前 `if (kms)`；component init 失败时
  `priv->kms = NULL` 再 `ERR_PTR(ret)`。

### 5.8 msm_smmu：splash 预映射与 secure domain 容错
- 文件：`msm/msm_smmu.c`
- 修法：见 4.4；另 `msm_smmu_one_to_one_map` 增加 `iommu_iova_to_phys == dest` 判断。

### 5.9 sde_encoder / sde_hw_catalog / sde_kms
- `sde_encoder_destroy()`：vid/cmd/phys 三指针分别判 `!= vid && != cmd` 再
  `ops.destroy`，末尾全部置 NULL，去掉 `num_phys_encs` 断言。
- `_sde_sspp_setup_dmas()`：`!exists[DMA_SUBBLK_INDEX]` 时从 0 扫描空闲 slot。
- `sde_cache_parse_dt()`：`llcc_slice_getd` 失败时清 bitmap 并 continue。
- `sde_kms.c`：connector 用 `!IS_ERR_OR_NULL`；bring-up 阶段跳过 DP；
  destroy 全部判空；`EARLY_MAP` 的 `-ENODEV` 视为不支持；`cont_splash_handoff`
  module param 默认 true，避免无 splash 时失败。

### 5.10 显示验证判据
- `dmesg | grep -iE "msm_drm|sde|dsi|dp"` 无 probe 失败；
- `/sys/class/drm/` 有 card0-* connector；`dumpsys display` 有 DisplayDeviceInfo；
- 触摸/UI 正常，状态栏时间/通知文本无截断。

## 6. 相机（camera-kernel / CamX / CVP / AF）

### 6.1 硬件表与 compatible
- 5.10 camera tree 默认不含 Lahaina 的 VFE580 / CSID580 / CSIPHY1.2.3 / CPAS580 表：
  从 5.4 vendor camera-kernel 平移 `cpastop_v580_*`、`cam_vfe580.*`、
  `cam_csiphy_1_2_3_hwreg.h`，并在 `camera_main.c`/Kbuild 打开
  `CONFIG_SPECTRA_CAMERA_IFE`、`CONFIG_LEDS_QTI_FLASH`。
- `of_machine_is_compatible()` 必须同时匹配 `qcom,lahaina` 与 `qcom,lahainap`；
  本机为 LahainaP，否则 CDM/CSID 仍走 480 逻辑。

### 6.2 CDM/SMMU 名称一致性
- `cam_cdm_hw_core.c` 的 CDM 名称必须与 SMMU 表 label 一致（cpas-cdm0、ife-cdm0/1/2）；
  5.10 缺少 lahainap 判断会报 `Cannot find name ...`，随后 VFE 超时。

### 6.3 VFE580 reset
- `cam_vfe_core.c` 中 `CAM_CPAS_TITAN_580_V100` 复用 VFE480 的 reset top-half 与
  `CAM_VFE_48X_TOP_RESET_MASK`，消除 `Reset Timeout`。

### 6.4 旧 DT 的 PM8008 需要 vendor 双驱动
- 5.4 vendor DTBO：`qcom,i2c-pmic`（0x8/0x9/0xc/0xd）→ `qcom,pm8008-chip` +
  `qcom,pm8008i/j-regulator`，LDO 子节点 `regulator@4000..4600`；上游简化版
  `qcom-pm8008.c` 使用 `regulators` 子节点，不匹配。
- 回移 `drivers/mfd/qcom-i2c-pmic.c` + `drivers/regulator/qcom_pm8008-regulator.c`，
  分别编 `qcom-i2c-pmic.ko`、`qcom_pm8008-regulator.ko`。
- 5.10 未导出 `regulator_lock()/regulator_unlock()`，去掉这两处加锁，串行化交给 chip mutex。
- 加载顺序：`i2c-msm-geni.ko` → `qcom-i2c-pmic.ko` → `qcom_pm8008-regulator.ko` →
  `camera.ko`；只改 base ramdisk 不够，最终生效的是最后解包的 overlay `modules.load`。
- probe 后 `/sys/class/regulator/*/name` 应有 `pm8008i_l1..l7`、`pm8008j_l1..l7` 与
  两路 `chip-en`（共 16 个）。

### 6.5 UBSAN bounds：CAM_SOC_MAX_REGULATOR
- 5.4 sensor DT 最多 6 项 `regulator-names`，5.10 默认 `CAM_SOC_MAX_REGULATOR=5`；
  `CONFIG_UBSAN_BOUNDS + UBSAN_TRAP` 下表现为 camera.ko 加载即 `BRK handler` panic。
- 修法：`cam_soc_util.h`、`cam_sensor_cmn_header.h`、`cam_csiphy_dev.h` 的 regulator
  上限统一提高到 8。

### 6.6 UAPI 必须与闭源 CamX 对齐
- 设备 userspace 是 Android 11 / 5.4 CamX，内核却是 5.10；`CAM_REQ_MGR_LINK_CONTROL`
  结构尺寸 32B vs 24B，`cam_private_ioctl` 静默返回 -EINVAL，StreamOn 被丢弃。
- 修法：camera UAPI 整目录回退 5.4 布局；`csiphy lane_assign→lane_mask` 翻译层；
  flash/query_cap 字段回退；补 blob type 10..14（CSID_CONFIG、SENSOR_DIMENSION、
  CSID_QCFA、SENSOR_BLANKING、TPG_CORE）与 cam_sync V2 事件 ABI。
- 判据：`CSLHwLinkControl` 不再 EINVAL，CamX acquire CSLHwIFE 并进入 StreamOn。

### 6.7 CDM / IFE 完成路径
- `cam_hw_cdm_reset_hw` 超时、`config_done` 30 ms 超时：补 CDM 1.2 的 reset/BL done
  完成路径、IRQ 状态解析与 `CAM_CPAS_TITAN_580_V100` 分支。
- `ife-cdm/ife` 的 `already got handle`：SMMU handle 去重（4.4）。

### 6.8 CVP（EVA 2.0）
- `libcvp2_1.so` 直接 `open("/dev/cvp")` 并下发 1984B ioctl；5.10 缺 EVA2.0 msm-cvp。
  移植 EVA2.0 `msm/cvp` 为外部模块 `msm-cvp.ko`，注册 `/dev/cvp`、加载 `evass.mbn`。
- secure ARP 缓冲要走 vendor `msm_ion` 的 `ION_SECURE_HEAP_ID` +
  `SECURE|CP_NON_PIXEL`，不能走普通 dma-heap；否则 `-95/-12`。
- `/dev/video34` 是旧 libcvp/msm_vidc 路径，不要为它写 V4L2 shim。

### 6.9 flash / 闪光灯
- `leds/qti-flash` 暴露 current/scale/hold 参数；工厂 DT 的 flash 节点字段与 5.10 结构
  不同，需要字段回退/翻译。
- 手电筒被占用通常是相机 probe 失败后 camera 模块 refcount 泄漏；先修相机 probe，
  不要单独改 flash。

### 6.10 CRM flush 与 provider SIGPIPE
- 现象：退出相机/切换摄像头后 provider 收到 SIGPIPE（signal 13）被 init 重启，
  App 报“无法连接到相机”。
- 根因：flush 后仍向已关闭的 cameraserver socket 回写 capture result。
- 修法：`cam_req_mgr` flush 时复位所有 pending pipeline slot 的 request/stream 字段，
  确保 flush 完成后不再有结果上报（提交 `camera: reset pending pipeline slots on flush`）。
- 判据：20+ 轮前后摄切换 + 预览点按 + 快门，provider PID 不变、`dmesg` 无
  `camera-provider... received signal 13`。

### 6.11 GT9764 对焦（AF）
- 工厂 5.4 驱动是 plain 10-bit WORD DAC；5.10 自定义 `vcm_map` 把 354..873 映到
  0..1023，同时误改了 INIT 的 `0x03 BYTE`（0x02→0x00），导致 AF 扫描到 0x3ff 无返程、
  `lens_pos=0`、afState 恒 PASSIVE_FOCUSED。
- 修法：默认 `map_en=0`；映射只作用于 WORD DAC，不碰 INIT 的 BYTE 写；INIT 序列保持
  0x02=2、0x03 BYTE=2、0x04=0、0x06=0、0x07=0x79。
- 判据：点按近/远目标时 VCM 在 354..882 往返细扫，`afState` 进入
  NOT_FOCUSED_LOCKED/FOCUSED_LOCKED；DAC 0→1023 截图配准缩放约 1.025，证明确实移动。
- 10–25 cm 近距全幅偏软先查光学景深/模组，不要用错误映射掩盖。

### 6.12 闭源 HAL 的 CFI/SIGABRT
- `camera.device@3.4-impl.so sProcessCaptureResult_3_4` 跨 DSO 调到
  `camera.device@3.5-impl.so __cfi_check` 失败会 SIGABRT；这是 vendor 预编译 HAL 的
  类型/生命周期问题，内核 4 个提交均不涉及 camera ABI。
- 先复现并抓 tombstone；若同一序列在工厂 5.4 内核也复现，记录为既有 HAL 问题，
  验收时避免“闪光灯开+快速切换+对焦+快门”叠加，并保留 provider 自动重启兜底。
- 不要为了绕过 CFI 去改内核 UAPI 或强制关 CFI。

## 7. USB（dwc3-msm / gadget / diag）

- 5.10 GKI 只有 `qcom,dwc3`/sdm845 兼容，工厂 DTB 是 `qcom,dwc-usb3-msm`；需要 vendor
  `dwc3-msm` 驱动 + xHCI DMA ops 兼容层。否则 USB 完全不枚举、ADB/diag 全无。
- 角色切换：`extcon`/`role-switch` 注册顺序要在 PHY 之前；否则 probe 拿到
  `-EPROBE_DEFER` 后不再重试。
- xHCI：5.10 的 `xhci-plat` 对 `dma_mask/coherent` 要求更严，补 `xhci DMA ops`
  兼容（提交 `usb: xhci: add DMA ops compatibility for dwc3-msm`）。
- gadget 组合：`mtp,diag,adb` 对应 PID 0x903A，`mtp,adb` 只有 0x4EE2 且无 diag；
  framework 切 MTP 时会写 `mtp,adb`，需要在 boot_completed 后用 service.d 脚本做一次
  原子 rebind（解绑 UDC → 清 f1..f9 → 0x05C6/0x903A → ffs.mtp/ffs.diag/ffs.adb →
  重新绑 UDC → 回填 sys.usb.config/state），并加冷却避免与 framework 竞态。
- 不要直接改 `/vendor`（dm-verity 只读）；持久化放 `/data/adb/service.d`。
- 验收：`sys.usb.state=mtp,diag,adb`；主机同时枚举 WPD + diag 903A(MI_01) + ADB；
  `svc usb setFunctions ptp` 正常且 guard 不误触发；重启后自动恢复。

## 8. 蓝牙（btpower / geni serial / firmware）

- 5.10 需要 `btpower`/`rfkill` 与 `msm_geni_serial` 的 tty 节点；工厂 DT 的
  `qcom,btpower` 节点保留，firmware 放 `/vendor/firmware`。
- 若 `bluetooth.enabled=false` 或 `state=OFF`：先查 `btpower` probe、`rfkill list`、
  `dmesg | grep -i bt`；再查 tty 是否被 UART console 占用。
- 验收：`dumpsys bluetooth_manager` 显示 `enabled: true state: ON`，能扫描到设备；
  冷启动后自动开启（`bluetooth.enabled` 持久属性）。

## 9. WiFi（qcacld-3.0 / cnss2）

- 构建时必须 `MODNAME=wlan`（`DYNAMIC_SINGLE_CHIP=wlan`），否则生成
  `qca_cld3_wlan.ko` 而不是 AOSP WiFi HAL 期望的 `/sys/module/wlan` 与 `/dev/wlan`。
- 依赖：`cnss2` 平台驱动 + `qca-wifi-host-cmn` + `fw-api`；WCN6855 用
  `CONFIG_CNSS_QCA6490=y`、PCI id 0x1103，firmware/board 文件放 `/vendor/firmware`。
- 验收：`/dev/wlan` 存在、`wlan0` 起来、连接 5 GHz AP、`ping` 网关与公网 0% 丢包；
  冷启动后自动连接（`WifiManager` 保存的网络）。

## 10. RTC 与系统时间

- 硬件是 PMK8350 RTC（`/dev/rtc0`，`rtc-pm8xxx` 驱动正常），但 RTC 寄存器可能由其他
  EE 持有，APPS 写会被 SPMI arbiter 拒绝（EPERM）。不要用强制放开所有权的补丁：
  网络对时/AlarmManager 写 RTC 时会触发 PMIC 复位（表现为无操作自动重启）。
- 安全方案：`/data/adb/mtp_time/epoch` + Magisk `service.d/99-mtp-time.sh`，
  开机早期 restore、运行期每 30 s 保存；完全断电后恢复到最后保存点（允许几十秒偏差）。
- 若确认 SPMI 所有权允许，可在 `rtc@6100` 加 `allow-set-time` 后验证 `hwclock -w`；
  任何情况下先验证不会复位。
- 验收：完全断电冷启动后 `date` 恢复到最近保存时间；`hwclock -w` 不触发重启。

## 11. 音频、传感器、GPU 等杂项

- 音频：`ASoC: bolero` 在 speaker 下电前先 mute WSA RX，避免 pop/杂音；
  `adsprpc`/`pm8008`/SSC sensor 模块按 5.4 vendor 实现回移。
- GPU：KGSL 对新内核的 draw object 大小校验更严，旧 userspace 会传更大结构；
  在 `kgsl` 命令解析处容忍旧尺寸（提交 `gpu: kgsl: tolerate larger draw object sizes
  from older clients`），否则 2x SAT/相机预览会冻结。
- 传感器：SSC/SEE 依赖 `sensors.ssc.so` 与 adsprpc；先确保 adsprpc probe，再看
  `sns_client` 是否注册。

## 12. 实机验证清单（每版本一次，单版本上机）

1. 冷启动：EPM `devicePower 0→1`，UART 抓完整日志；确认无 900E/panic/bootloop。
2. 70 s 内 UART shell + ADB 同时可用；`uname -r` 为目标版本。
3. `sys.boot_completed=1`；`sys.usb.state=mtp,diag,adb`；主机枚举三接口。
4. WiFi 连接、网关/公网 ping；BT enabled/ON；电池 USB powered/status=3。
5. 相机：`dumpsys media.camera` 5 devices；前后摄预览/拍照；后摄点按 AF 闭环；
   20 轮切换 + 点按 + 快门 provider PID 不变。
6. 时间：`date` 正确；完全断电后 epoch 恢复；RTC 不强写。
7. 回滚：恢复原 boot/vendor_boot/dtbo，确认基线行为一致；记录三分区 sha256。
8. 证据：UART 日志、dmesg、logcat、截图/照片、tombstone（如有）、命令与退出码。

## 13. 多版本升级策略（5.15 / 6.1 / 6.6 / 6.12 / 6.18）

- Android 11 userspace 只针对 5.10 vendor 模块；更高版本先交付“provider 基线”：
  clk/rpmh/pmic/pinctrl/geni/phy/storage(ufs/smmu/ice)/pil/glink/smem/smp2p/tsens/usb，
  目标是在实机跑到 first-stage init、UFS 可见、UART/USB 可用；不要声称完整 Android
  功能。
- 每版用对应 ACK 分支的 `Module.symvers` 构建 `gki/<branch>`，并做 2.2 的 ABI union 复核。
- 6.x 默认 4K 页；`CONFIG_LOCALVERSION="-4k"` 必须与内核 Image 一致。
- 旧 5.4 DTB 可以启动 5.10；5.15+ 先沿用同一 DTB/DTBO 做最小 boot，失败再按
  `gki/<branch>/device-tree` 的 overlay（如 tsens）逐项补，不要一次改整套 DTS。
- 一次只刷一个版本；测试前备份分区，测试后回滚到 5.10 或工厂基线。

## 14. 提交与交付规范

- 作者统一 `cctv18 <85936817+cctv18@users.noreply.github.com>`；Linux 主线 commit 风格：
  `subsystem: scope: subject`，正文写根因、修法、验证结果。
- 不写环境硬编码路径、任务编号、日期后缀到文件/分支/提交。
- 每分支保留完整 `.git`；交付前 `git fsck`、逐分支 `git log`、作者/路径审计、
  `README`/`BUILD`/`VERIFICATION`/`SHA256`。
- 交付打包包含 kernel.git 与 vendor（含 device-tree），
  两者各有 8 个同名分支。
