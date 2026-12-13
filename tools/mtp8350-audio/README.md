MTP8350 handset capture routing
===============================

The MTP8350 board wires its onboard microphone to DMIC3: SWR_MIC2 ->
TX SMIC MUX2 -> TX DEC2.  The stock Android 11 audio HAL configuration
for this LAHAINA target describes handset-mic as dmic1 (SWR_MIC0), which
is not populated on this board, so a capture opened through the normal
HAL path returns near-silence even though the DAPM graph reports every
widget as powered.

The mixer_paths*.xml files in this directory are the vendor files with a
single board change: every handset-mic path selects dmic3 instead of
dmic1.  Keep the five variants together; the HAL chooses one from the
board ID at boot.

The HAL has two copies of these files in some vendor images:

  /vendor/etc/audio/sku_lahaina/mixer_paths*.xml   (normally loaded)
  /vendor/etc/mixer_paths*.xml                     (fallback copy)

Install the files into both locations of the vendor image (or bind-mount
them from a persistent overlay) and restart vendor.audio-hal and
audioserver.  Do not edit /vendor on a dm-verity image at runtime.

Verification on the target:

  * tinymix/debugfs shows DMIC3 on the TX SMIC MUX2 path;
  * tinycap or an AudioRecord(MIC) capture has peak > 5000 and RMS >
    1000 for normal room noise (dmic1 gives peak < 400);
  * speaker playback and microphone capture can run at the same time.

Related machine-driver change: the LAHAINA ASoC machine driver must keep
the card-level OF DAPM routes and add them individually after card
registration.  Otherwise the TX SWR_INPUT <- WCD_TX_OUTPUT bridge is
missing and the codec-side capture path never closes.
