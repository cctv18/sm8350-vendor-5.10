# Lahaina audio lifecycle providers

The audio PDR, notifier, SSR sources and headers derive from the existing
audio-kernel tree, imported from Qualcomm clo/la/platform/vendor/opensource/
audio-kernel commit d5397f5c5813bbffaa7526ea0a0433c012adc746. These isolated
providers preserve the original consumer interfaces without changing the
older audio techpack or ACK kernel. Load the service registry, subsystem and
QRTR providers first, then q6_pdr_dlkm before q6_notifier_dlkm.

The locator callback copies its single audio domain into owned storage before
returning. Its response pointer is never retained. Reject registration before
the domain is ready, and replay framework readiness to a late consumer. A
consumer retains the PDR module until deregistration. Module removal drains
the locator callback through service_locator_sync before destroying SRCU.
The drain API requires callers to stop submission and must not run inside a
locator callback. It does not cancel or truncate a pending remote timeout.

Audio state delivery uses the SRCU list without reacquiring the registration
mutex: unregister may hold that mutex while draining the very same callback.
Consumer lifetime is pinned until successful deregistration. Validate domains
and names, preserve notifier-registration errors and release SRCU resources
only after underlying PDR/SSR registrations have drained. Clients must not
unregister their own SRCU callback from within that callback.

Extracted-function regressions demonstrate owned domain storage and the
registration/callback lock-cycle fix. Physical two-cycle tests used a local
locator mapping for avs/audio, then subscribed to the actual ADSP audio_pd
service at instance 74. Framework readiness, real UP/DOWN, two same-name
consumers, unified deregistration and provider reload were observed. The
local mapping is a diagnostic fixture, not a replacement for Android's
service-locator daemon. These results do not qualify APR, PCM playback,
recording, codecs, routing or complete audio functionality.

## APR transport and sound event framework

The APR v2, RPMSG transport and sound event sources come from the same
Qualcomm audio-kernel commit d5397f5c5813bbffaa7526ea0a0433c012adc746.
The maintained copies retain the CORE, AFE, ASM, ADM and other original
consumer APIs. Build and load snd_event_dlkm before apr_dlkm, after the
PDR and upper audio notifier providers. The existing board node uses
qcom,msm-audio-apr with qcom,subsys-name set to apr_adsp.

Use native debug printing instead of a private IPC log API. Accept a
successful TAL wait independently of its positive remaining-jiffies
return value. Serialize callback removal with RX dispatch and clear all
transport slots at initialization. Drain notifier callbacks and pending
APR work before removing children, transport and sound event resources.

Validate the signed transport length before any packet access, accept
header-only messages, and bound both the header and declared packet by
the received frame. Do not read a basic response status unless both
payload words exist. Reject null, empty and negative transport writes.
The public send API still requires a kernel caller to provide storage at
least as large as its declared packet size.

Extracted-function regressions cover packet bounds, TAL wait success and
cleanup order. Physical RPMSG/APR tests repeated DSP state and framework
version queries across two complete provider reloads: state 1, framework
2.9.0.0 and eight service API entries were returned by the real ADSP.
A local service-locator mapping was used only in the diagnostic ramdisk.
These results do not qualify PCM, codecs, recording or Android audio.
Sound-event master/client interaction and full consumer lifetime tests
remain additional qualification requirements.
