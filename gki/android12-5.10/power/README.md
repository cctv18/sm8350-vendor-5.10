# Lahaina legacy RPMh and regulator-backed GDSC providers

The RPMh, proxy-consumer, GDSC and accompanying native headers originate in
msm-5.4 commit 76237a6abbb8a64d53a74f23ee789d52c3579c2a, from drivers/regulator,
drivers/clk/qcom and include. The board retains separate active and sleep
votes, aggregate ARC/VRM/XOB resources and proxy-consumer handoff.
The matching ACK5.10 regulator API replaces direct regulator-core private
structure access with regulator_get_drvdata. The parent-clocked callbacks
check regulator_is_enabled and hold a balanced regulator_enable/disable vote
while accessing registers, instead of inspecting a parent consumer layout or
locking private core mutexes. All paths release the acquired vote and retain
negative errors. No private regulator header is required. The GDSC driver's existing GPL-2.0-only license is also expressed
as MODULE_LICENSE for external-module modpost.

Build the complete external Kbuild against the exact pinned ACK and compiler.
External declaration options select the actual command-db and RPMh providers;
they do not change the GKI kernel configuration or exported KMI allowlist.
A build must import cmd_db_read_addr, cmd_db_read_aux_data,
cmd_db_read_slave_id, rpmh_write and rpmh_write_async rather than disabled
inline implementations. Load cmd-db, qcom-rpmh and interconnect suppliers
before these two providers and load their consumers afterward.

Early board probes observed legacy power resources and GDSC platform devices
binding. This does not certify full hardware functionality, suspend/resume,
independent GKI updates or the remaining multimedia consumers.
