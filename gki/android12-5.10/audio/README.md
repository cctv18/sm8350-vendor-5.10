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
