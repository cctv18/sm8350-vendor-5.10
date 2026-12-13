---
name: gki-baseline-upgrade
description: MTP8350（SM8350 LahainaP，Android 11 vendor）从 5.4 工厂基线升级到 GKI 2.0 各版本（5.10/5.15/6.1/6.6/6.12/6.18）的驱动与板级适配方法：显示、相机、音频、USB、蓝牙、WiFi、RTC、时钟/SMMU/存储 provider，源码组织、ABI/vermagic、打包刷写与实机验证；供其他机型和其他 GKI 版本逐步补充。
---

# GKI 基线升级手册（MTP8350 / Lahaina）

本手册记录把已在工厂 5.4 基线验证过的 Qualcomm vendor 驱动迁移到 GKI 2.0 新内核时，
实际踩过并修好的问题。每条包含根因、最小修法、验证判据。新版本先按第 2 节流程建立
可复现构建，再按子系统逐项移植；不要先改驱动再补构建。

## 1. 适用范围与源码布局

- 目标机型：MTP8350 / SM8350 LahainaP，Android 11 userspace，vendor 分区只读（dm-verity）。
- 已验证主线：android13-5.10（5.10.272），display/camera/audio/USB/BT/WiFi/RTC
  全部实机通过。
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

### 4.6 GENI GSI 串口/I2C 栈（5.10 android12）
- 现象：GENI I2C 控制器不注册，`GENI_IF_DISABLE_RO` bit0 恒为 1，寄存器 FIFO 路径被硬件关闭；
  UART 只有内核 earlycon，没有 `/dev/ttyHS0`。
- 根因：Lahaina 的 GENI 实例由 GSI DMA 引擎承载，5.10 默认的 qcom-geni-se FIFO 驱动
  不适用于该硬件；必须使用 vendor 的 gpi + msm-geni-se + i2c-msm-geni + msm_geni_serial。
- 修法：从 android13 树平移 gpi/msm-geni-se/i2c-msm-geni/msm_geni_serial；模块文件名
  保持旧 modules.load 期望的名字（msm_geni_se.ko、i2c_msm_geni.ko 等）；从第一阶段
  boot ramdisk 的 modules.load 删除旧 qcom-geni-se/qcom_geni_serial，避免 duplicate symbol。
- 判据：`/dev/ttyHS0` 出现、884000/990000/a94000.i2c 三个适配器注册、FTS 触摸 probe 成功。

### 4.7 GDSC regulator 的父级投票不能放在 regulator ops 内
- 现象：系统运行一段时间（尤其相机/GPU 空闲掉电）后整机 UI 卡死，屏幕与按键
  无响应；`ps -A -o pid,stat,comm` 可见 surfaceflinger 处于 `D` 状态，栈为
  `arm_smmu_map_sg -> pm_runtime_resume -> rpm_resume`；同时 btpower、camera、
  display composer、kgsl workqueue 多个线程都堵在 `regulator_lock_dependent`。
- 根因：regulator core 的 `_regulator_enable/_disable` 已经在
  `regulator_lock_dependent()` 的 ww_mutex 上下文里递归处理 `rdev->supply`；
  若 GDSC regulator 的 `.enable/.disable/.set_mode` 回调里再调用
  `regulator_enable(rdev->supply)`/`regulator_disable(rdev->supply)`，会以新的
  ww_acquire_ctx 重入同一 regulator 锁域，触发自死锁并长期占住全局 regulator 锁。
- 修法：删除 GDSC ops 内的 `gdsc_parent_get()/gdsc_parent_put()`，父级供电完全交给
  regulator core；不能在 regulator 回调里操作同一 supply。
- 判据：冷启动后反复开关相机 20 次、亮灭屏与 GPU 空闲掉电后，surfaceflinger 不再
  进入 `D` 状态，`regulator_lock_dependent` 无长期等待者。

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

### 6.13 synx bind ops 与 CVP provider SIGABRT
- 现象：相机预览打开瞬间 camera provider 在 `CVPNode::ExecuteProcessRequest` 报错并
  `SignalRecoveryCondition` → SIGABRT，随后 adb 掉线/系统卡死。
- 根因：camera.ko 编译时未定义 `CONFIG_MSM_GLOBAL_SYNX`，`cam_sync_probe()` 没有调用
  `cam_sync_register_synx_bind_ops()`；synx 的 `bind_vtbl[SYNX_TYPE_CSL]` 为空，
  `synx_bind()` 返回 `invalid bind ops for 0`，CVP 会话创建失败后 provider 自杀。
- 修法：camera.ko 的 KCFLAGS 增加 `-DCONFIG_MSM_GLOBAL_SYNX=1` 和 synx-port 的 include
  路径；`KBUILD_EXTRA_SYMBOLS` 同时包含 synx 与 leds-qti-flash 的 Module.symvers；
  启动时先加载 synx-driver.ko 再加载 camera.ko，并把 `camera.ko: synx-driver.ko` 写进
  modules.dep。
- 判据：Camera2 预览出图、拍照文件写入 DCIM、dmesg 无 `invalid bind ops`、无 CVP abort。

### 6.14 CSIPHY lane 统计、CPHY 速率与 sensor MCLK
- lane 统计：5.10 CSIPHY 按 lane group 累加时容易只保留最后一组，导致 lane_cnt 偏小；
  应按所有 active lane 求和。IMX586 实测 lane_assign=0x210 → lane_mask=0x7、
  lane_enable=0x2a、lane_cnt=3。
- CPHY：5.10 缺少 per-lane data-rate 表；从 android13/5.4 平移后，
  data_rate=1914500000 应命中 BW=4332000000 的 table[0]。
- MCLK：DT 的 `clk_rate` 往往只填 `CAM_NOMINAL_VOTE`，`cam_sensor_util.c` 的
  SENSOR_MCLK 分支必须回退到 nominal vote；否则请求 24 MHz 实际仍是 19.2 MHz，
  sensor 无 SOF、CRM 一直 Skip Frame。
- 判据：打开相机时 `cam_cc_mclk0_clk_src` 为 24 MHz，CSID2 有 SOF，预览出图。
## 7. USB（dwc3-msm / gadget / diag）

- 5.10 GKI 只有 `qcom,dwc3`/sdm845 兼容，工厂 DTB 是 `qcom,dwc-usb3-msm`；需要 vendor
  `dwc3-msm` 驱动 + xHCI DMA ops 兼容层。否则 USB 完全不枚举、ADB/diag 全无。
- 角色切换：`extcon`/`role-switch` 注册顺序要在 PHY 之前；否则 probe 拿到
  `-EPROBE_DEFER` 后不再重试。
- xHCI：5.10 的 `xhci-plat` 对 `dma_mask/coherent` 要求更严，补 `xhci DMA ops`
  兼容（提交 `usb: xhci: add DMA ops compatibility for dwc3-msm`）。
- gadget 组合：`mtp,diag,adb` 对应 PID 0x903A，`mtp,adb` 只有 0x4EE2 且无 diag；
  framework 切 MTP 时会写 `mtp,adb`。不要在 boot_completed 后做“解绑 UDC → 清
  f1..f9 → 重设 0x05C6/0x903A → 重新绑 UDC”的原子 rebind：这会让主机看到两次
  枚举，Windows 每次都记 WPD-MTPClassDriver 1006，MTP/adb/diag 还可能全部下线。
- 正确做法（单次枚举）：保持 `persist.vendor.usb.controller.default=none`，让 init
  只建 ffs 链接而不 attach；等 `sys.boot_completed=1`、system_server 已打开 MTP
  ep0、`sys.usb.config` 连续 10 s 稳定后，再发布真实 controller 并只写一次 UDC。
  正常路径绝不 unbind；只有 attach 失败才允许一次受控 rearm。参考实现见
  `tools/mtp8350-usb/00-mtp-usb-init.sh`。
- 不要直接改 `/vendor`（dm-verity 只读）；持久化放 `/data/adb/service.d` 或
  vendor init service。脚本必须幂等：Magisk 可能把 service.d 启动两次，用
  mkdir 锁和 boot_id 校验避免并发 attach。
- 验收：`sys.usb.state=mtp,diag,adb`；主机同时枚举 WPD + diag 903A(MI_01) + ADB；
  `svc usb setFunctions ptp` 正常且 guard 不误触发；重启后自动恢复。

### 7.1 MTP 文件传输必须做双向实测

- 只看到设备管理器里的 WPD 或“Lahaina for arm64”不等于 MTP 可用；枚举成功但
  文件操作失败时，问题通常在 gadget 重新绑定、MTP responder 或 host 侧 WPD
  缓存，而不是 USB 控制器本身。
- Windows 侧用 Shell COM 做真实复制，不要依赖资源管理器人工观察：
  `Shell.Application.Namespace(17)` 找到设备，进入
  `内部共享存储空间/Download`，`CopyHere($item, 16)` 写入，等待 5 s 后用
  `adb shell sha256sum` 对比主机文件摘要。
- 反向复制用 `CopyHere($item, 0)` 并等待 15–20 s；MTP 枚举与传输都是异步的，
  flags=16 在部分 Windows 版本上会静默不落地。
- 模式切换后必须重复一次双向复制；`svc usb setFunctions` 只接受单个 function
  （mtp/ptp/rndis/midi），带 `adb` 的复合列表会失败，测试时不要因此误判 MTP。
- 验收：主机写入与读回的文件 SHA-256 均与源文件一致；Android 侧
  `/sdcard/Download/...` 可见；重启和 USB 重枚举后仍可复制。

### 7.2 双口独立配置：被控端口与 5 项连接模式
- Lahaina 的两个 DWC3 能力不同：`a600000.dwc3` 是调试口，仅注册为固定外设（没有
  `usb_role` class），`a800000.dwc3` 带 `usb-role-switch`，可 host/device 切换。
  UI/脚本判断“当前被控口”必须以 `/config/usb_gadget/g1/UDC` 为准：
  `a600000.dwc3`→USB0，`a800000.dwc3`→USB1。不要去读
  `/sys/class/usb_role/a600000.dwc3-role-switch/role`（节点不存在，读空会让
  device_port=none、UI 无选中项、通知误报“无被控端口”）。
- 5 项连接模式（MTP/PTP/MIDI/USB 网络共享/不传输）属于“被控模式”，不是固定属于
  USB0。组合映射：MTP=`mtp,diag,adb`(903A)、PTP=`ptp,adb`(4EE6)、
  MIDI=`midi,adb`(4EE9)、RNDIS=`rndis,diag,adb`(902D)、不传输=`diag,adb`(901D)。
- MTP/RNDIS/不传输由 init.qcom.usb.rc 的完整 composition 处理，写
  `sys.usb.config`；PTP/MIDI 由 vendor USB HAL 生成 PID，调用
  `svc usb setFunctions ptp|midi`，不要带 adb 列表。切换前把
  `vendor.usb.controller`/`sys.usb.controller` 指向实际 device UDC；切换后验证
  `sys.usb.state` 与主机 PID。
- Windows 的 RNDIS 驱动 `rndiscmp.inf` 只匹配 `USB\Class_EF&SubClass_04&Prot_01`
  或 `USB\MS_COMP_RNDIS&MS_SUBCOMP_5162001`。5.10 默认 f_rndis 暴露裸
  `MS_COMP_RNDIS` 会 error 28；需把 IAD 改为 EF/04/01（`usb_f_rndis_ef.ko`）并在
  `os_desc/interface.rndis` 写 compatible_id=RNDIS、sub_compatible_id=5162001。
- RNDIS 起来后 dnsmasq 可能晚于 Windows 首次 DHCP：在 tether_on 末尾做一次
  `usb0 down/up` 触发主机重新 DHCP，主机应拿到 192.168.220.x、能 ping
  192.168.220.38。
- UI 必须“选择即生效”（无“应用”按钮），两个端口选项顺序统一为“设备→主机”，
  删除无效的“系统 USB 设置”入口；切换完成后 3–15 s 内刷新状态，否则脚本已生效
  但界面仍显示旧值。
- 部署脚本必须保持 LF：Windows 编辑器把 service.d 脚本写成 CRLF 时，Magisk
  开机执行 `sh` 会在首行报语法错误、ADB/MTP/diag 全部不 bind，且无明显提示。
  每次更新后 `sh -n`、`sha256sum` 比对，并在重启后验证 `sys.usb.state`。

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

## 10. 电源、充电与 RTC 时间

- 硬件是 PMK8350 RTC（`/dev/rtc0`，`rtc-pm8xxx` 驱动正常），但 RTC 寄存器可能由其他
  EE 持有，APPS 写会被 SPMI arbiter 拒绝（EPERM）。不要用强制放开所有权的补丁：
  网络对时/AlarmManager 写 RTC 时会触发 PMIC 复位（表现为无操作自动重启）。
- 安全方案：`/data/adb/mtp_time/epoch` + Magisk `service.d/99-mtp-time.sh`，
  开机早期 restore、运行期每 30 s 保存；完全断电后恢复到最后保存点（允许几十秒偏差）。
- 把 restore 和 saver 拆开：restore-only 脚本放 `post-fs-data.d`，读到 epoch 后加上
  `/proc/uptime` 的整秒数再 `date "@$((epoch+uptime))"`；saver 留在 `service.d`，
  且只有在当前时钟仍早于 epoch 时才回拨。若让 late_start 的 service 每次都 restore，
  它会把已经走过几十秒的时钟再拨回 epoch，冷启动后反而更慢。
- 完全断电的停机时间无法由 AP 得知（本板 `rtc0` 读 1970），冷启动残差 =
  保存间隔 + 停机时间，30 s 保存时通常在 1 min 内；有 NITZ/NTP 时以网络时间为准。
- 先确认绝对时间，不要只看“重启后 epoch 能恢复”。若 epoch 是在错误时钟下写入的，
  每次冷启动都会忠实地恢复同一个错误值（实测出现过整机比主机慢 7200 s，而脚本
  仍显示 restore 成功）。判据是冷启动后 `date +%s` 与主机 epoch 的差值，正常应
  小于一个保存周期加断电/启动时间；发现固定偏移时同时重写 `epoch` 与 `epoch.bak`，
  等至少一个保存周期后再断电验证。
- `/sys/class/rtc/rtc0/date` 可能是 1970-01-01，说明 AP 侧没有可用的电池 RTC；
  此时 epoch 文件就是唯一的绝对时间源。`date "@<epoch>"` 在 root shell 可用，
  不要把 `INTERVAL` 设得比循环 `sleep` 大，否则实际保存周期会被 sleep 拖长。
- 若确认 SPMI 所有权允许，可在 `rtc@6100` 加 `allow-set-time` 后验证 `hwclock -w`；
  任何情况下先验证不会复位。
- 验收：完全断电冷启动后 `date` 恢复到最近保存时间；`hwclock -w` 不触发重启。

### 10.1 充电状态：开机时 VBUS 已在位但 USB online 未锁存
- 现象：冷启动时 USB 线一直插着，`/sys/class/power_supply/usb/online=0`，
  `dumpsys battery` 无 AC powered，状态栏不显示充电图标；重新插拔后又正常。
- 根因：部分 charger 固件在开机时不会锁存 USB online，第一次属性读取还可能超时
  （`battery_chg_write: Error, timed out sending message`），但 `USB_VOLT_NOW` 已能读到
  5 V 左右。
- 修法：`qti_battery_charger.c` 的 `usb_psy_get_prop()` 在 ONLINE 为 0 时回退读取
  `USB_VOLT_NOW`，≥4,000,000 µV 则返回 online=1；不要依赖 charger 固件主动上报。
- 判据：EPM 冷启动（VBUS 从 0→1，不再插拔）后 `usb/online=1`、`dumpsys battery`
  AC powered=true、状态栏电池图标带充电闪电。
- 注意：此固件对 CDP 的 `POWER_SUPPLY_PROP_INPUT_CURRENT_LIMIT` 写入会返回
  `rc=516`/超时，ICL 由固件内部策略管理；不要为了让电流为正而反复强写 ICL。
  100% 满电时 charger 终止、fuel gauge 报 Discharging 属正常终止状态。

## 11. 音频、传感器、GPU 等杂项

- 音频：`ASoC: bolero` 在 speaker 下电前先 mute WSA RX，避免 pop/杂音；
  `adsprpc`/`pm8008`/SSC sensor 模块按 5.4 vendor 实现回移。
- GPU：KGSL 对新内核的 draw object 大小校验更严，旧 userspace 会传更大结构；
  在 `kgsl` 命令解析处容忍旧尺寸（提交 `gpu: kgsl: tolerate larger draw object sizes
  from older clients`），否则 2x SAT/相机预览会冻结。
- 传感器：SSC/SEE 依赖 `sensors.ssc.so` 与 adsprpc；先确保 adsprpc probe，再看
  `sns_client` 是否注册。

### 11.1 触摸（st_fts）IRQ 卡死与卸载路径

- 现象：屏幕触摸突然无事件，音量/电源键仍有效；`/dev/input/event2` 仍存在，
  `dumpsys input` 显示设备 enabled，FTS 仍报告 SenseON，但 `/proc/interrupts`
  中 fts 计数长时间不增长，I2C adapter 处于 runtime suspended。
- 先用只读命令区分“芯片坏”与“host IRQ 被关”：
  `cat /sys/bus/i2c/devices/0-0049/fts_appid`、`fts_mode_active`、
  `fts_strength_frame`（先 `echo 1 > .../fts_strength_frame`）。若 strength frame
  能返回真实互容数据，说明 I2C 与固件仍活，问题在 host IRQ 状态机或 event work。
- 根因通常不是单点：`fts_interrupt_handler()` 先 `disable_irq_nosync()` 再
  `queue_work()`，只有 event work 末尾才 `enable_irq()`；worker 丢失、I2C 重试、
  suspend/resume 竞态都会让 IRQ 永久保持 disabled。原驱动还没有幂等的
  enable/disable 计数，容易 unbalanced。
- 修法：用 `test_and_set_bit/test_and_clear_bit` 跟踪 host IRQ 状态，封装
  `fts_irq_disable_nosync/sync` 与 `fts_irq_enable`；`fts_irq_enable()` 在
  `resume_bit==0` 或 `sensor_sleep==true` 时不得重新打开。增加 2 s 周期的
  delayed work，IRQ 持续 disabled 超过 5 s 时先强制 enable，再
  `fts_system_reset()`；失败则 `fts_chip_powercycle()` 后重试 reset、
  `fts_mode_handler(info, 1)` 与 `fts_enableInterrupt()`。
- 卸载路径同样会制造“重启/无法再次 probe”的假象：`fts_remove()` 里
  `drm_panel_notifier_register()` 应为 `drm_panel_notifier_unregister()`；
  `device_destroy(class, DCHIP_ID_0)` 会误删同 dev_t 的第一个设备，留下
  `touch_aoi`，再次 bind 报 `sysfs: cannot create duplicate filename`。改为按
  `info->aoi_dev/aoi_cmd_dev/test_cmd_dev/i2c_cmd_dev` 指针逐个
  `device_unregister()`，再 `class_destroy()` 并把全局 class 置 NULL。
- `fts_chip_powercycle()` 与 `fts_chip_powercycle2()` 的稳压器使能顺序要按
  AVDD(bus) 先、DVDD(pwr) 后；原代码把 `pwr_reg` 条件套在 `bus_reg` 上，实际
  可能只使能一路。
- 验证：通过 DRIVER_TEST 的 `fts_irq_test` 写入 1 注入 IRQ disabled，等待 8 s，
  应看到 `IRQ stalled for ... ms, recovering`，状态回到 `disabled=0`，IRQ 计数
  继续增长；再执行 i2c driver `unbind`/`bind`，`/dev/input/event2` 与
  `/sys/class/fts` 均应重建且无 duplicate 报错。
- 注意：修复 `fts_remove()` 前不要用 `rmmod st_fts` 作为恢复手段；旧卸载路径
  可能直接触发整机重启。

### 11.2 音频采集：板载 DMIC 通道与 HAL mixer_paths

- 现象：扬声器 FTM 用例正常，DAPM 里 AMIC1/ADC1/MIC BIAS1/TX SWR_INPUT 全部 On，
  但 HAL `AudioRecord(MIC)` 和 `tinycap` 的 PCM 近似全零（peak≈2，rms≈0.7）。
- 先做通道矩阵，不要假设“内置麦克风=AMIC1”。在 Lahaina 上用 tinymix 把
  `TX SMIC MUX` 依次切到 SWR_MIC0..3，分别 tinycap 2 s；本板实测：
  dmic1/SWR_MIC0 peak 14、dmic2/SWR_MIC1 peak 19、dmic3/SWR_MIC2 peak 25345、
  dmic4/SWR_MIC3 peak 13。真正接线的是 DMIC3：SWR_MIC2 → TX SMIC MUX2 → TX DEC2。
- 根因在 HAL 配置而不是 codec 驱动：`/vendor/etc/audio/sku_lahaina/mixer_paths*.xml`
  把 `handset-mic` 映射到 `dmic1`（板上未贴片）。把该 path 改为 `dmic3` 后，
  AudioRecord 从 peak 337/rms 49 变为 peak 22936/rms 5173。
- 同一份 XML 在 vendor 镜像里可能有两份：`/vendor/etc/audio/sku_lahaina/` 是正常
  加载路径，`/vendor/etc/` 是 fallback；两处都要改，并重启 vendor.audio-hal 与
  audioserver 后复测。dm-verity 镜像不要原地改，用 Magisk overlay 或重建 vendor
  镜像；overlay 目录是 f2fs，post-fs-data 时 `/vendor` 可能尚未挂载，需要
  post-fs-data + service 两段兜底。
- 机器驱动侧还有一条独立条件：`msm_asoc_machine_probe()` 不能把
  `card->of_dapm_routes` 整表清零。保留该表，在 card 注册后逐条
  `snd_soc_dapm_add_routes(&card->dapm, &route[i], 1)`，缺失的可选 widget 单条
  失败即跳过；本板日志为 `added 64 of 65 optional OF DAPM routes`，缺的只是
  `PCM_OUT → HAP_IN`（无 haptics）。否则 TX SWR_INPUT ← WCD_TX_OUTPUT 桥接路由
  不存在，模拟侧永远不会闭合。
- 验收：FTM `mm-audio-ftm -tc 52` 输出 `test 52 success`（需先停 audioserver/
  audio-hal，否则 PCM busy）；HAL 采集 peak>5000、rms>1000；播放 1 kHz 立体声的
  同时采集能在 1000 Hz 看到谱峰。参考配置与说明在 `tools/mtp8350-audio/`。

## 12. 实机验证清单（每版本一次，单版本上机）

1. 冷启动：EPM `devicePower 0→1`，UART 抓完整日志；确认无 900E/panic/bootloop。
2. 70 s 内 UART shell + ADB 同时可用；`uname -r` 为目标版本。
3. `sys.boot_completed=1`；`sys.usb.state=mtp,diag,adb`；UDC 为 configured 且
   每次启动只 attach 一次；主机同时枚举 WPD/diag 903A MI_01/ADB 903A MI_02，
   WPD 事件无 1006/1007/1008；MTP 双向复制并比对 SHA-256。
4. WiFi 连接、网关/公网 ping；BT enabled/ON 且 `Discovering: true`（射频环境无
   广播设备时记录 GATT scan 计数，不要伪称扫到设备）；电池 USB powered，
   100% 满电时 status=3/Discharging 属正常终止。
5. 相机：`dumpsys media.camera` 5 devices；前后摄预览/拍照；后摄点按 AF 闭环；
   20 轮切换 + 点按 + 快门 provider PID 不变。
6. 时间：`date +%s` 与主机 epoch 的差值小于保存周期；完全断电后 epoch 恢复且
   绝对时间不出现固定偏移；RTC 不强写。
7. 触摸：`/dev/input/event2` 存在，`fts_strength_frame` 返回真实数据；注入
   IRQ disabled 后 watchdog 能在 5–8 s 内恢复；unbind/bind 不产生 duplicate
   节点；连续亮灭屏/相机切换后触摸仍可用。
8. 回滚：恢复原 boot/vendor_boot/dtbo，确认基线行为一致；记录三分区 sha256。
9. 证据：UART 日志、dmesg、logcat、截图/照片、tombstone（如有）、命令与退出码。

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

