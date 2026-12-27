// SPDX-License-Identifier: GPL-2.0
/*
 * Samsung S5KHM2 108MP raw sensor skeleton for sweet_k6a.
 *
 * Measured on the unit: main rear sensor, MCLK 19.2 MHz, supplies
 * cam_vio 1.8 V / cam_vdig 1.05 V / cam_vana 2.8 V, reset GPIO26,
 * MCLK GPIO15, CCI master 0, CSIPHY0. Identity s5khm2 (AAC module)
 * from the HAL configuration on the running system.
 *
 * Honest limits: no published register table for this sensor was
 * found in downstream kernel source; Qualcomm sensor settings live
 * in the closed sensormodule binary and MediaTek tables in a closed
 * imgsensor module. This skeleton therefore powers the sensor,
 * reads and logs the chip ID, and refuses streaming with
 * -EOPNOTSUPP until a real mode table is extracted and validated.
 * The binned preview size below is the sensor's 12MP mode shape,
 * not a claim that it streams.
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/units.h>
#include <media/v4l2-cci.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>

#define S5KHM2_MCLK_FREQ	(192 * HZ_PER_MHZ / 10)	/* 19.2 MHz, measured */
#define S5KHM2_REG_CHIP_ID	CCI_REG16(0x0000)
/* Candidate ID from the s5khm2sp variant; logged, not enforced. */
#define S5KHM2_CHIP_ID_CANDIDATE 0x1ad2

#define S5KHM2_PREVIEW_WIDTH	4000
#define S5KHM2_PREVIEW_HEIGHT	3000

struct s5khm2 {
	struct device *dev;
	struct regmap *regmap;
	struct clk *mclk;
	struct gpio_desc *reset_gpio;
	struct regulator *vdda;
	struct regulator *vddd;
	struct regulator *vddio;

	struct v4l2_subdev sd;
	struct media_pad pad;
};

#define to_s5khm2(_sd) container_of(_sd, struct s5khm2, sd)

static int s5khm2_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct s5khm2 *sensor = to_s5khm2(sd);
	int ret;

	ret = regulator_enable(sensor->vddd);
	if (ret)
		return ret;
	ret = regulator_enable(sensor->vdda);
	if (ret)
		goto disable_vddd;
	ret = regulator_enable(sensor->vddio);
	if (ret)
		goto disable_vdda;
	ret = clk_prepare_enable(sensor->mclk);
	if (ret)
		goto disable_vddio;

	/* Release reset after supplies and MCLK are up. */
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(1000, 2000);
	return 0;

disable_vddio:
	regulator_disable(sensor->vddio);
disable_vdda:
	regulator_disable(sensor->vdda);
disable_vddd:
	regulator_disable(sensor->vddd);
	return ret;
}

static int s5khm2_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct s5khm2 *sensor = to_s5khm2(sd);

	gpiod_set_value_cansleep(sensor->reset_gpio, 1);
	clk_disable_unprepare(sensor->mclk);
	regulator_disable(sensor->vddio);
	regulator_disable(sensor->vdda);
	regulator_disable(sensor->vddd);
	return 0;
}

static int s5khm2_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct s5khm2 *sensor = to_s5khm2(sd);

	if (!enable)
		return 0;

	/* No validated mode register table yet: refuse explicitly. */
	dev_err(sensor->dev,
		"streaming not supported: no validated S5KHM2 mode table\n");
	return -EOPNOTSUPP;
}

static int s5khm2_enum_mbus_code(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->index)
		return -EINVAL;
	code->code = MEDIA_BUS_FMT_SRGGB10_1X10;
	return 0;
}

static int s5khm2_get_fmt(struct v4l2_subdev *sd,
			  struct v4l2_subdev_state *state,
			  struct v4l2_subdev_format *fmt)
{
	fmt->format.width = S5KHM2_PREVIEW_WIDTH;
	fmt->format.height = S5KHM2_PREVIEW_HEIGHT;
	fmt->format.code = MEDIA_BUS_FMT_SRGGB10_1X10;
	fmt->format.field = V4L2_FIELD_NONE;
	return 0;
}

static const struct v4l2_subdev_video_ops s5khm2_video_ops = {
	.s_stream = s5khm2_s_stream,
};

static const struct v4l2_subdev_pad_ops s5khm2_pad_ops = {
	.enum_mbus_code = s5khm2_enum_mbus_code,
	.get_fmt = s5khm2_get_fmt,
	.set_fmt = s5khm2_get_fmt,
};

static const struct v4l2_subdev_ops s5khm2_ops = {
	.video = &s5khm2_video_ops,
	.pad = &s5khm2_pad_ops,
};

static int s5khm2_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct s5khm2 *sensor;
	struct v4l2_fwnode_endpoint ep = {
		.bus_type = V4L2_MBUS_CSI2_DPHY,
	};
	u64 chip_id = 0;
	int ret;

	sensor = devm_kzalloc(dev, sizeof(*sensor), GFP_KERNEL);
	if (!sensor)
		return -ENOMEM;
	sensor->dev = dev;

	sensor->regmap = devm_cci_regmap_init_i2c(client, 16);
	if (IS_ERR(sensor->regmap))
		return dev_err_probe(dev, PTR_ERR(sensor->regmap),
				     "CCI regmap init failed\n");

	sensor->mclk = devm_v4l2_sensor_clk_get(dev, NULL);
	if (IS_ERR(sensor->mclk))
		return dev_err_probe(dev, PTR_ERR(sensor->mclk),
				     "MCLK get failed\n");
	if (clk_get_rate(sensor->mclk) != S5KHM2_MCLK_FREQ)
		dev_warn(dev, "MCLK %lu Hz, measured board value is 19.2 MHz\n",
			 clk_get_rate(sensor->mclk));

	sensor->reset_gpio = devm_gpiod_get_optional(dev, "reset",
						     GPIOD_OUT_HIGH);
	if (IS_ERR(sensor->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(sensor->reset_gpio),
				     "reset GPIO get failed\n");

	sensor->vdda = devm_regulator_get(dev, "vdda");
	if (IS_ERR(sensor->vdda))
		return dev_err_probe(dev, PTR_ERR(sensor->vdda), "vdda\n");
	sensor->vddd = devm_regulator_get(dev, "vddd");
	if (IS_ERR(sensor->vddd))
		return dev_err_probe(dev, PTR_ERR(sensor->vddd), "vddd\n");
	sensor->vddio = devm_regulator_get(dev, "vddio");
	if (IS_ERR(sensor->vddio))
		return dev_err_probe(dev, PTR_ERR(sensor->vddio), "vddio\n");

	ret = v4l2_fwnode_endpoint_alloc_parse(dev_fwnode(dev), &ep);
	if (ret)
		return ret;
	v4l2_fwnode_endpoint_free(&ep);

	v4l2_i2c_subdev_init(&sensor->sd, client, &s5khm2_ops);
	sensor->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	sensor->pad.flags = MEDIA_PAD_FL_SOURCE;
	sensor->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	ret = media_entity_pads_init(&sensor->sd.entity, 1, &sensor->pad);
	if (ret)
		return ret;

	pm_runtime_set_active(dev);
	pm_runtime_enable(dev);
	pm_runtime_idle(dev);

	ret = pm_runtime_resume_and_get(dev);
	if (ret)
		goto err_entity;

	ret = cci_read(sensor->regmap, S5KHM2_REG_CHIP_ID, &chip_id, NULL);
	if (ret)
		dev_warn(dev, "chip ID read failed: %d\n", ret);
	else
		dev_info(dev, "chip ID 0x%04llx (candidate 0x%04x, unconfirmed)\n",
			 chip_id, S5KHM2_CHIP_ID_CANDIDATE);

	pm_runtime_put(dev);

	ret = v4l2_async_register_subdev_sensor(&sensor->sd);
	if (ret)
		goto err_pm;

	return 0;

err_pm:
	pm_runtime_disable(dev);
err_entity:
	media_entity_cleanup(&sensor->sd.entity);
	return ret;
}

static void s5khm2_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct s5khm2 *sensor = to_s5khm2(sd);

	v4l2_async_unregister_subdev(sd);
	media_entity_cleanup(&sensor->sd.entity);
	pm_runtime_disable(sensor->dev);
	if (!pm_runtime_status_suspended(sensor->dev))
		s5khm2_power_off(sensor->dev);
	pm_runtime_set_suspended(sensor->dev);
}

static const struct of_device_id s5khm2_of_match[] = {
	{ .compatible = "samsung,s5khm2" },
	{ }
};
MODULE_DEVICE_TABLE(of, s5khm2_of_match);

static const struct dev_pm_ops s5khm2_pm_ops = {
	SET_RUNTIME_PM_OPS(s5khm2_power_off, s5khm2_power_on, NULL)
};

static struct i2c_driver s5khm2_i2c_driver = {
	.driver = {
		.name = "s5khm2",
		.of_match_table = s5khm2_of_match,
		.pm = &s5khm2_pm_ops,
	},
	.probe = s5khm2_probe,
	.remove = s5khm2_remove,
};
module_i2c_driver(s5khm2_i2c_driver);

MODULE_DESCRIPTION("Samsung S5KHM2 camera sensor skeleton");
MODULE_LICENSE("GPL");
