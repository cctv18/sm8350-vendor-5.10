# Qualcomm IPCC and SMP2P providers

## Provenance

Import drivers/mailbox/qcom-ipcc.c and drivers/soc/qcom/smp2p.c from
Qualcomm CodeLinaro clo/la/kernel/msm-5.10, branch kernel.lnx.5.10.r1-rel,
commit f0d3a745fcd8d11ba17e0747b72ed337c174def4. IPCC matches the native
ACK revision byte-for-byte. SMP2P retains the downstream pending IRQ,
restart acknowledgement, wakeup and state handling. Its private diagnostic
IPC ring is replaced by printk debug messages, not a protocol-success stub.

SMP2P removal disables IRQ wake and drains the devres IRQ before freeing
its wakeup source, entries, domain, mailbox and name. Run
check-remove-lifetime.py with smp2p.c and a disposable output directory.
The host harness invokes the actual extracted remove function.

## Loading and observations

Load qcom-hwspinlock, qcom-smem and qcom-ipcc before qcom-smp2p. Use the
existing three-cell IPCC IRQ and two-cell mailbox descriptions. The four
original SMP2P edges retain their local/remote IDs, item IDs and entries.
No DT compatible alias or interrupt number substitution is required.

An early physical regression observed IPCC and all four SMP2P edges bound.
Before loading SMP2P the outbound items were absent. After loading they
had magic 0x504d5324, version 1, SSR feature 1, 16-entry capacity and the
original DT names for modem, ADSP, SLPI and CDSP. Drain/unload and reload
returned zero and reproduced the same outbound metadata. The diagnostic
observer made no writes. Normal SMP2P setup allocated and initialized its
outbound firmware items and kicked the peer through IPCC.

Remote firmware was not booted, so inbound items remained absent. Binding,
outbound setup and a no-peer reload do not qualify remote handshake,
interrupt traffic, subsystem restart, suspend, hibernation, live-consumer
removal or complete Android operation. Do not unload providers with live
consumers or force a remote subsystem restart as an observation shortcut.
