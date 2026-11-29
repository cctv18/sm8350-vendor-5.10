# AOP QMP mailbox for the firmware device tree

Import drivers/mailbox/msm_qmp.c, include/linux/mailbox/qmp.h and
include/linux/soc/qcom/qcom_aoss.h from Qualcomm clo/la/kernel/msm-5.10,
kernel.lnx.5.10.r1-rel, commit f0d3a745fcd8d11ba17e0747b72ed337c174def4.
Use the existing qcom,qmp-mbox node and its IPCC mailbox/interrupt. The
native AOSS shim is disabled by the matching ACK configuration and returns
ENODEV if requested; it is not silently emulated.

Replace the private IPC logger with printk diagnostics. In removal, free
and drain only an actually requested receive IRQ, balance enabled wake,
unregister mailbox clients, cancel initialized TX or timeout work and
release the IPCC channel before device-managed memory disappears. Handle
probe failure without freeing an unrequested IRQ or an error pointer.

The AOP owns mcore.link_state_ack and mcore.ch_state_ack. Do not reset those
words while initializing local state. A live peer need not send another
interrupt if it has already acknowledged the up link. Complete the local
link event from that valid observed acknowledgement. Actual channel open
still waits for the peer's channel handshake; no success is fabricated.

Run check-peer-ack.py with msm_qmp.c and a disposable directory to verify
peer-owned acknowledgements survive reinitialization. Run
check-remove-lifetime.py similarly for direct, shim and failed-IRQ cleanup.
These extracted-function tests do not stand in for firmware negotiation.

The board diagnostic opened and closed a real AOP channel, unloaded and
reloaded the provider, then repeated the channel handshake successfully.
With the original bulk descriptor write the second request timed out with
EAGAIN. Preserving the peer ACK words allowed the same diagnostic and all
ten PIL nodes to bind. A separate link-down experiment timed out and was
rejected; it is not part of this implementation. No arbitrary QMP payload,
remote firmware boot, suspend or hibernation is qualified by this check.
