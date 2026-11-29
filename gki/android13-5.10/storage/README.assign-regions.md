# SCM memory region descriptor interface

The qcom_scm_assign_mem_regions wrapper is imported from Qualcomm
clo/la/kernel/msm-5.10, kernel.lnx.5.10.r1-rel, commit
f0d3a745fcd8d11ba17e0747b72ed337c174def4. It forwards the caller's
physical descriptor arrays and byte sizes to the existing SCM assignment
implementation. The native assignment descriptor layout agrees with that
revision. No extra ownership, VM permission or success policy is added.

This interface is provided by the single existing qcom-scm module, not a
second SCM implementation. Consumers must supply the DMA/coherency and
lifetime requirements of the upstream secure-buffer implementation.

Run check-regions-wrapper.py with qcom_scm.c and a disposable output
directory. The extracted-wrapper test intercepts the secure-call boundary,
checks all buffer addresses and sizes and verifies negative firmware error
propagation. It is not an actual memory reassignment test. Loading this
provider on the board and reading storage does not qualify reassignment.
The PAS init-image API remains the native three-argument buffer/size API;
do not expose the downstream two-argument DMA API under the same symbol.
