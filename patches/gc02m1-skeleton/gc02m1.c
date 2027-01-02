// SPDX-License-Identifier: GPL-2.0
/*
 * GalaxyCore GC02M1 raw sensor skeleton for sweet_k6a.
 *
 * Measured on the unit: macro rear sensor (OFilm module, identity
 * from the HAL configuration on the running system), stock slot
 * 3 (CAMM_RESET), CSIPHY3, MCLK 19.2 MHz on GPIO16,
 * reset GPIO24, supplies vdda 2.8 V / vcustom1 1.8 V / vddio 1.8 V.
 * Stock gives this slot no cam_vdig supply; instead a
 * cam_v_custom1 supply at 1.8 V (vcustom1 here) and a third
 * GPIO, CAMM_CUSTOM1 on GPIO88 shared with the depth slot,
 * whose function is unmeasured: this skeleton does not drive
 * it. CSIPHY3 is shared with the depth slot.
 *
 * Honest limits: no published register table for this sensor was
 * found in downstream kernel source; Qualcomm sensor settings live
 * in the closed sensormodule binary. This skeleton therefore
 * powers the sensor in the same order as the s5khm2 skeleton
 * (supply order and the 1 ms reset delay are carried over, not
 * measured for this part), reads and logs a candidate chip ID,
 * and refuses format enumeration and streaming with -EOPNOTSUPP
 * until a real mode table is extracted from the unit's
 * sensormodule data and validated. No I2C address, CSI lane
 * count or mode dimension is claimed anywhere in this file:
 * none of those is measured yet, so no board DTS node exists
 * and this built-in driver probes nothing for now.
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

#define GC02M1_MCLK_FREQ	(192 * HZ_PER_MHZ / 10)	/* 19.2 MHz, measured */
/*
 * Candidate chip-ID register: GalaxyCore family convention in this tree
 * (gc05a2/gc08a3 read CCI_REG16(0x03f0)); unconfirmed for
 * this part.
 * The value is logged only, never enforced, and no expected
 * value is claimed.
 */
#define GC02M1_REG_CHIP_ID	CCI_REG16(0x03f0)

struct gc02m1 {
	struct device *dev;
	struct regmap *regmap;
	struct clk *mclk;
	struct gpio_desc *reset_gpio;
	struct regulator *vdda;
	struct regulator *vcustom1;
	struct regulator *vddio;

	struct v4l2_subdev sd;
	struct media_pad pad;
};

#define to_gc02m1(_sd) container_of(_sd, struct gc02m1, sd)

static int gc02m1_power_on(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct gc02m1 *sensor = to_gc02m1(sd);
	int ret;

	ret = regulator_enable(sensor->vdda);
	if (ret)
		return ret;
	ret = regulator_enable(sensor->vcustom1);
	if (ret)
		goto disable_vdda;
	ret = regulator_enable(sensor->vddio);
	if (ret)
		goto disable_vcustom1;
	ret = clk_prepare_enable(sensor->mclk);
	if (ret)
		goto disable_vddio;

	/* Release reset after supplies and MCLK are up. */
	gpiod_set_value_cansleep(sensor->reset_gpio, 0);
	usleep_range(1000, 2000);
	return 0;

disable_vddio:
	regulator_disable(sensor->vddio);
disable_vcustom1:
	regulator_disable(sensor->vcustom1);
disable_vdda:
	regulator_disable(sensor->vdda);
	return ret;
}

static int gc02m1_power_off(struct device *dev)
{
	struct v4l2_subdev *sd = dev_get_drvdata(dev);
	struct gc02m1 *sensor = to_gc02m1(sd);

	gpiod_set_value_cansleep(sensor->reset_gpio, 1);
	clk_disable_unprepare(sensor->mclk);
	regulator_disable(sensor->vddio);
	regulator_disable(sensor->vcustom1);
	regulator_disable(sensor->vdda);
	return 0;
}

static int gc02m1_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct gc02m1 *sensor = to_gc02m1(sd);

	if (!enable)
		return 0;

	/* No validated mode register table yet: refuse explicitly. */
	dev_err(sensor->dev,
		"streaming not supported: no validated GC02M1 mode table\n");
	return -EOPNOTSUPP;
}

static int gc02m1_enum_mbus_code(struct v4l2_subdev *sd,
				 struct v4l2_subdev_state *state,
				 struct v4l2_subdev_mbus_code_enum *code)
{
	/* No measured mode shape yet: refuse rather than invent one. */
	return -EOPNOTSUPP;
}

static int gc02m1_get_fmt(struct v4l2_subdev *sd,
			  struct v4l2_subdev_state *state,
			  struct v4l2_subdev_format *fmt)
{
	/* No measured mode dimensions yet: refuse rather than invent. */
	return -EOPNOTSUPP;
}

static const struct v4l2_subdev_video_ops gc02m1_video_ops = {
	.s_stream = gc02m1_s_stream,
};

static const struct v4l2_subdev_pad_ops gc02m1_pad_ops = {
	.enum_mbus_code = gc02m1_enum_mbus_code,
	.get_fmt = gc02m1_get_fmt,
	.set_fmt = gc02m1_get_fmt,
};

static const struct v4l2_subdev_ops gc02m1_ops = {
	.video = &gc02m1_video_ops,
	.pad = &gc02m1_pad_ops,
};

static int gc02m1_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct gc02m1 *sensor;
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
	if (clk_get_rate(sensor->mclk) != GC02M1_MCLK_FREQ)
		dev_warn(dev, "MCLK %lu Hz, measured board value is 19.2 MHz\n",
			 clk_get_rate(sensor->mclk));

	sensor->reset_gpio = devm_gpiod_get_optional(dev, "reset",
						     GPIOD_OUT_HIGH);
	if (IS_ERR(sensor->reset_gpio))
		return dev_err_probe(dev, PTR_ERR(sensor->reset_gpio),
				     "reset GPIO get failed\n");

	sensor->vdda = devm_regulator_get(dev, "vdda");
	if (IS_ERR(sensor->vdda))
		return dev_err_probe(dev, PTR_ERR(sensor->vdda), "vdda");
	sensor->vcustom1 = devm_regulator_get(dev, "vcustom1");
	if (IS_ERR(sensor->vcustom1))
		return dev_err_probe(dev, PTR_ERR(sensor->vcustom1), "vcustom1");
	sensor->vddio = devm_regulator_get(dev, "vddio");
	if (IS_ERR(sensor->vddio))
		return dev_err_probe(dev, PTR_ERR(sensor->vddio), "vddio");
	ret = v4l2_fwnode_endpoint_alloc_parse(dev_fwnode(dev), &ep);
	if (ret)
		return ret;
	v4l2_fwnode_endpoint_free(&ep);

	v4l2_i2c_subdev_init(&sensor->sd, client, &gc02m1_ops);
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

	ret = cci_read(sensor->regmap, GC02M1_REG_CHIP_ID, &chip_id, NULL);
	if (ret)
		dev_warn(dev, "candidate chip ID read failed: %d\n", ret);
	else
		dev_info(dev,
			 "candidate chip ID reg 0x03f0 = 0x%04llx (unconfirmed, not enforced)\n",
			 chip_id);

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

static void gc02m1_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct gc02m1 *sensor = to_gc02m1(sd);

	v4l2_async_unregister_subdev(sd);
	media_entity_cleanup(&sensor->sd.entity);
	pm_runtime_disable(sensor->dev);
	if (!pm_runtime_status_suspended(sensor->dev))
		gc02m1_power_off(sensor->dev);
	pm_runtime_set_suspended(sensor->dev);
}

static const struct of_device_id gc02m1_of_match[] = {
	{ .compatible = "galaxycore,gc02m1" },
	{ }
};
MODULE_DEVICE_TABLE(of, gc02m1_of_match);

static const struct dev_pm_ops gc02m1_pm_ops = {
	SET_RUNTIME_PM_OPS(gc02m1_power_off, gc02m1_power_on, NULL)
};

static struct i2c_driver gc02m1_i2c_driver = {
	.driver = {
		.name = "gc02m1",
		.of_match_table = gc02m1_of_match,
		.pm = &gc02m1_pm_ops,
	},
	.probe = gc02m1_probe,
	.remove = gc02m1_remove,
};
module_i2c_driver(gc02m1_i2c_driver);

MODULE_DESCRIPTION("GalaxyCore GC02M1 camera sensor skeleton");
MODULE_LICENSE("GPL");
