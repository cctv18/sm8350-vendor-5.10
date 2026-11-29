# Qualcomm service registry clients

The locator, notifier, private QMI descriptors and public service headers
derive from Qualcomm clo/la/kernel/msm-5.10 commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4, under drivers/soc/qcom and
include/soc/qcom. Service identifiers, state values, messages and exported
consumer APIs remain unchanged. These clients use the QRTR/QMI and subsystem
notifier providers in the sibling pil and glink directories.

Cache notifier heads by service path and instance until module exit. Consumer
registration pins the module; unregister drains its SRCU callback and drops
that reference without destroying a head used by another consumer or queued
work. Callers must unregister before freeing their notifier blocks. Explicit
PD restart requests return -ENOTCONN when no live endpoint matches. Never
force removal with active consumers.

Suppress callback publication while a QMI client is being constructed. On
teardown unregister the SSR source, stop producer callbacks, drain QMI, event
and indication work while the connection remains usable, then release the
handle and queues. Only after all clients drain may cached SRCU heads be
destroyed. A failed lookup follows the same cleanup discipline.

The locator uses an ordered private workqueue and releases initialized QMI
handles on lookup failure, signal or timeout. Module exit drains outstanding
requests before releasing the client. Callers retain their notifier and
callback owner until the final LOCATOR_UP or LOCATOR_DOWN notification; the
API does not provide per-request cancellation. Copy response data during the
callback, since the provider releases it afterwards.

Pagination uses cumulative offsets, copies each page into its output offset
and verifies valid fields, page bounds, progress, totals and database revision.
Repeated requests use the same live client but independently allocated lists.
Tests compile the actual affected functions against host API fixtures; pass
the source file and a disposable output directory to each Python script.

Physical early-init tests completed two notifier unload/reload cycles with
shared consumers, separate instance handles, continued delivery after one
consumer unregistered and a matching indication ACK. Two locator reload
cycles each completed two asynchronous five-domain queries, with three pages
at offsets 0, 2 and 4, validated names, instance IDs and service data, then
unloaded cleanly. The peers were local diagnostic QMI services, not modem or
DSP firmware. This does not qualify real PDR recovery, service restart,
suspend, Android integration or a complete GKI release.

Callback owners can use service_locator_sync after stopping new submissions
to drain the private locator workqueue before unloading. Never call it from
a locator callback; requests can wait for their documented remote timeout.
