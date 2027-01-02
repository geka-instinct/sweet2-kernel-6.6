// SPDX-License-Identifier: GPL-2.0-only
/*
 * FPC fingerprint-over-QSEE driver skeleton for sweet_k6a.
 *
 * Audited textually (2026-12-27) from the published series
 * "[PATCH 0/4] Add FPC1540 fingerprint sensor support through
 * QSEE" (Armandas Kvietkus, 2026-11-24, linux-arm-msm):
 * drivers/misc/fpc1540-tee.c (512 lines), binding
 * Documentation/devicetree/bindings/misc/fpc,fpc1540-tee.yaml
 * (74 lines), plus patch 1/4 adding qcom_scm_qseecom_app_start /
 * _app_shutdown / _services_image_load to qcom_scm. No external
 * script was executed; the patches were read as text only.
 *
 * What that series establishes: on some Qualcomm phones the
 * sensor sits on a QUP serial engine owned by the secure world,
 * a QSEE trusted application drives it, and Linux only powers
 * and resets the sensor, takes the finger interrupt, loads the
 * TA (split .mdt/.bNN image, optional cmnlib64 services image)
 * and passes commands through /dev/fpc_tee ioctls
 * (POWER/RESET/CMD/IRQ_CLEAR, magic 0xBB), with interrupts
 * reported via poll()/read(). That matches my stock tree shape
 * exactly: fingerprint_fpc is a platform node under /soc with
 * no bus, no reg, no supplies -- only irq gpio57, reset gpio58
 * and pinctrl states. No SPI bus is invented here.
 *
 * What is NOT established on my unit, and why this is a
 * skeleton that refuses to pretend:
 *  - Chip identity: my stock compatible is "fpc,fpc1020", the
 *    published driver is for the FPC1540. Whether my sensor is
 *    an FPC1540 (or a sibling the same TA drives) is unproven
 *    until the TA from my own firmware is identified.
 *  - TA / cmnlib64 firmware names: pending my firmware files;
 *    the binding requires firmware-name, this skeleton does
 *    not invent one.
 *  - vdd supply: stock node names none; unmeasured.
 *  - memory-region: the binding requires a reserved region
 *    bridged whole to QSEE (QSEE reads past the image end);
 *    no such dedicated region is measured in my stock tree.
 *  - qcom_scm_qseecom_app_start/_shutdown/
 *    _services_image_load do not exist in my 7.1 tree yet
 *    (only app_get_id/app_send), so TA loading cannot work
 *    until patch 1/4 of that series (or equivalent) lands.
 *  - Reset polarity / IRQ edge: stock gpio flags are 0
 *    (active-high) and interrupt type 0 (unspecified); the
 *    published alioth example uses GPIO_ACTIVE_LOW reset and
 *    IRQ_TYPE_EDGE_RISING. Mine follows the measured flags;
 *    the edge type is driver-derived, not measured.
 *
 * So probe() parses what is measured, logs the gaps, and
 * fails with -ENOSYS. Nothing here enrolls a finger; that
 * still needs the TA, the Android HAL, and a device test.
 */
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>

struct fpc_tee_skeleton {
	struct device *dev;
	struct regulator *vdd;
	struct gpio_desc *reset;
	struct gpio_desc *irq_gpio;
	const char *ta_name;
	const char *lib_name;
	int irq;
};

static irqreturn_t fpc_tee_skeleton_irq(int irq, void *data)
{
	struct fpc_tee_skeleton *fpc = data;

	/* Published driver: ignore edges where the line is low
	 * again; they are not a finger. */
	if (fpc->irq_gpio && !gpiod_get_value_cansleep(fpc->irq_gpio))
		return IRQ_HANDLED;

	pm_wakeup_event(fpc->dev, 1000);
	return IRQ_HANDLED;
}

static int fpc_tee_skeleton_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct fpc_tee_skeleton *fpc;
	int ret;

	fpc = devm_kzalloc(dev, sizeof(*fpc), GFP_KERNEL);
	if (!fpc)
		return -ENOMEM;
	fpc->dev = dev;

	/* Optional here, required by the published binding: the
	 * names come from my own firmware files, not a guess. */
	of_property_read_string_index(dev->of_node, "firmware-name",
				      0, &fpc->ta_name);
	of_property_read_string_index(dev->of_node, "firmware-name",
				      1, &fpc->lib_name);

	fpc->vdd = devm_regulator_get_optional(dev, "vdd");
	if (IS_ERR(fpc->vdd))
		return dev_err_probe(dev, PTR_ERR(fpc->vdd),
				     "bad vdd supply\n");

	fpc->reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(fpc->reset))
		return dev_err_probe(dev, PTR_ERR(fpc->reset),
				     "no reset gpio\n");

	fpc->irq_gpio = devm_gpiod_get_optional(dev, "irq", GPIOD_IN);
	if (IS_ERR(fpc->irq_gpio))
		return dev_err_probe(dev, PTR_ERR(fpc->irq_gpio),
				     "bad irq gpio\n");

	fpc->irq = platform_get_irq(pdev, 0);
	if (fpc->irq < 0)
		return fpc->irq;

	ret = devm_request_threaded_irq(dev, fpc->irq, NULL,
					fpc_tee_skeleton_irq,
					IRQF_ONESHOT, dev_name(dev), fpc);
	if (ret)
		return ret;

	device_init_wakeup(dev, true);
	enable_irq_wake(fpc->irq);
	platform_set_drvdata(pdev, fpc);

	/*
	 * Honest stop: without the TA name from my firmware, a
	 * measured vdd, a reserved memory-region, and the
	 * qcom_scm app-start calls (absent in this tree), there
	 * is nothing truthful to expose to userspace yet.
	 */
	dev_err(dev,
		"skeleton only: TA name %s, vdd %s, memory-region %s; "
		"qcom_scm_qseecom_app_start not in tree\n",
		fpc->ta_name ?: "missing",
		fpc->vdd ? "present" : "missing",
		of_property_present(dev->of_node, "memory-region") ?
			"present" : "missing");
	return -ENOSYS;
}

static const struct of_device_id fpc_tee_skeleton_of_match[] = {
	{ .compatible = "fpc,fpc1540-tee" },
	{ }
};
MODULE_DEVICE_TABLE(of, fpc_tee_skeleton_of_match);

static struct platform_driver fpc_tee_skeleton_driver = {
	.probe = fpc_tee_skeleton_probe,
	.driver = {
		.name = "fpc1540-tee",
		.of_match_table = fpc_tee_skeleton_of_match,
	},
};
module_platform_driver(fpc_tee_skeleton_driver);

MODULE_DESCRIPTION("FPC fingerprint sensor through a QSEE trusted application (skeleton)");
MODULE_LICENSE("GPL");
