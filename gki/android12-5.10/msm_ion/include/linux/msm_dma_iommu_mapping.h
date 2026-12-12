#ifndef _MSM_DMA_IOMMU_MAPPING_COMPAT_H
#define _MSM_DMA_IOMMU_MAPPING_COMPAT_H

#include <linux/dma-mapping.h>

static inline int msm_dma_map_sg_attrs(struct device *dev,
		struct scatterlist *sg, int nents, enum dma_data_direction dir,
		struct dma_buf *dmabuf, unsigned long attrs)
{
	return dma_map_sg_attrs(dev, sg, nents, dir, attrs);
}

static inline void msm_dma_unmap_sg_attrs(struct device *dev,
		struct scatterlist *sg, int nents, enum dma_data_direction dir,
		struct dma_buf *dmabuf, unsigned long attrs)
{
	dma_unmap_sg_attrs(dev, sg, nents, dir, attrs);
}

static inline void msm_dma_buf_freed(void *buffer) { }


#ifndef DMA_ATTR_FORCE_COHERENT
#define DMA_ATTR_FORCE_COHERENT 0UL
#endif
#ifndef DMA_ATTR_FORCE_NON_COHERENT
#define DMA_ATTR_FORCE_NON_COHERENT 0UL
#endif
#ifndef DMA_ATTR_DELAYED_UNMAP
#define DMA_ATTR_DELAYED_UNMAP 0UL
#endif

static inline bool dev_is_dma_coherent_hint_cached(struct device *dev)
{
	return false;
}

#endif
