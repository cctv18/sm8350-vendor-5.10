obj-m := msm_ion.o
msm_ion-objs := ion.o ion_buffer.o ion_dma_buf.o ion_heap.o \
	heaps/msm_ion.o heaps/msm_ion_dma_buf.o heaps/ion_msm_page_pool.o \
	heaps/ion_msm_system_heap.o heaps/ion_carveout_heap.o \
	heaps/ion_system_secure_heap.o heaps/ion_cma_heap.o heaps/ion_secure_util.o
ccflags-y += -I$(src)/include -I$(src) -I$(src)/heaps -I$(src)/../compat/include
ccflags-y += -DCONFIG_ION=1 -DCONFIG_ION_MSM_HEAPS=1 -DCONFIG_ION_CARVEOUT_HEAP=1 -DCONFIG_ION_CMA_HEAP=1
ccflags-y += -DCONFIG_QCOM_SECURE_BUFFER=1 -DCONFIG_QCOM_SECURE_BUFFER_MODULE=1
ccflags-y += -include $(src)/include/linux/msm_ion.h
ccflags-y += -DDMA_ATTR_FORCE_COHERENT=0UL -DDMA_ATTR_DELAYED_UNMAP=0UL
ccflags-y += -D_LINUX_MSM_DMA_IOMMU_MAPPING_H
