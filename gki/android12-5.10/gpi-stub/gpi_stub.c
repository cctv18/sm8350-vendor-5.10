// SPDX-License-Identifier: GPL-2.0-only
/*
 * Placeholder GPI DMA supplier for GENI clients.
 *
 * The GKI build does not provide the GPI DMA driver, but the SoC device tree
 * lists it as a DMA supplier of the QUP serial engines.  fw_devlink then keeps
 * every GENI client permanently deferred before its probe is even called.
 * Binding this stub marks the supplier as ready so the clients can probe and
 * use their FIFO paths, which is what the I2C/SPI drivers do when no DMA
 * channel is requested.
 */

#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>

static int gpi_dma_stub_probe(struct platform_device *pdev)
{
	dev_info(&pdev->dev, "registered as GENI DMA supplier placeholder\n");
	return 0;
}

static const struct of_device_id gpi_dma_stub_match[] = {
	{ .compatible = "qcom,gpi-dma" },
	{ }
};
MODULE_DEVICE_TABLE(of, gpi_dma_stub_match);

static struct platform_driver gpi_dma_stub_driver = {
	.probe = gpi_dma_stub_probe,
	.driver = {
		.name = "gpi-dma-stub",
		.of_match_table = gpi_dma_stub_match,
	},
};
module_platform_driver(gpi_dma_stub_driver);

MODULE_DESCRIPTION("GPI DMA supplier placeholder for GENI clients");
MODULE_LICENSE("GPL v2");
