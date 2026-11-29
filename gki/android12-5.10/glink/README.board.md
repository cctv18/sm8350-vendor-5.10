# Board GLINK edge lifecycle

Import drivers/soc/qcom/glink_probe.c and drivers/rpmsg/qcom_glink_spss.c
from Qualcomm clo/la/kernel/msm-5.10, kernel.lnx.5.10.r1-rel, commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4. The original device tree has
separate qcom,glink edge nodes, not native remoteproc glink-edge children.

The downstream SMEM transport separates register and start. Start it
explicitly and preserve registration/start errors, removing partial state
on failure. Prepare the edge before firmware powerup; the subsequent
powerup notification is idempotent. Release the edge after shutdown or
powerup failure. Scope edge lists to the bound platform device, retain node
references and drain notifiers before unregistering transport in removal.
Unknown transports fail rather than silently leaving null callbacks.

The SPSS implementation starts its native transport internally. Preserve
that behavior and balance device registration when probe/start fails.
Private IPC logging becomes normal printk diagnostics; no protocol or
secure-operation result is replaced with success. Register the SPSS module
before glink-probe. All other SMEM, IPCC, notifier and native GLINK providers
must already be available. Load before users open subsystem devices.

check-smem-register.py exercises successful startup and registration/start
failure propagation. check-lifecycle.py exercises pre-powerup startup,
idempotent post-powerup, shutdown removal and propagated notifier errors.
These tests extract the real functions but use controlled boundary fixtures.

A physical ADSP probe invoked only subsystem_get/put: no manual transport
registration remained in the observer. Two original firmware cycles reached
SSCTL and GLINK traffic, then shutdown/unload completed. The platform GLINK
provider subsequently unloaded and reloaded, and the qcom,glink node bound.
The diagnostic did not start SPSS or qualify its MMIO/FIFO protocol. Other
edges, crash restart, powerup-failure hardware recovery and suspend remain
separate verification gates. A notifier error is reported but the existing
subsystem framework does not make that callback an atomic firmware veto.
