Qualification status: android12-5.10
=====================================

Built and board-probed:
  * 60 provider modules (clk, interconnect, pinctrl, geni, phy, rpmh, smem,
    smp2p, glink, qmp, pil, pmic, adc-tm, tsens, cpufreq, storage, usb, ice)
  * APR transport and snd_event lifecycle, with real ADSP firmware query
    (APR state 1, framework 2.9.0.0, eight services) on two cycles
  * first-stage init read the super metadata, created five logical maps and
    mounted them read-only; SELinux stayed enforcing

Not yet qualified on this branch:
  * full Android userspace boot with this module set as the only module source
  * PCM playback/capture through the audio DSP
  * display, camera and WLAN with these modules

Every board run used a UART console and rolled back to the recorded partition
hashes afterwards.  No run wrote the vendor or userdata partitions.
