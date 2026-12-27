// SPDX-License-Identifier: GPL-2.0-only
/*
 * FourSemi FS16xx (FS1815) smart-PA driver draft for sweet_k6a.
 *
 * Register map, sequences and preset format audited textually
 * (2026-12-27) from the published vendor driver:
 * LineageOS/android_kernel_motorola_sm6225, branch lineage-22.2,
 * techpack/audio/asoc/codecs/foursemi/ (fs16xx.c 1718 lines,
 * fs16xx_regs.h, fs16xx_preset.{c,h}, fs16xx_calibration.c).
 * Xiaomi's sweet_k6a-r-oss branch carries no fs16xx at all
 * (audio techpack not included), so this is the vendor reference.
 * No vendor script was executed; files were read as text only.
 *
 * What is real here, from that source:
 *  - 8-bit register address, 16-bit big-endian values, max reg 0xE8
 *  - ID register 0x03 (vendor accepts high byte 0x06=FS1818,
 *    0x0B=FS1896; the FS1815 value is NOT in that source, so an
 *    unknown ID is logged, not rejected)
 *  - hw_params: PLLCTRL3 (0xC3) format word, I2SCTRL (0x04)
 *    sample-rate field, bclk/ws ratio must be 32/48/64
 *  - power: PLLCTRL4 (0xC4) enable-all, SYSCTRL (0x09) PWDN/AMPE
 *  - mute: SYSCTRL AMPE bit
 *  - preset firmware: fs1801_left.preset / fs1801_right.preset,
 *    packed header, version 0x0A01, CRC16 over header fields +
 *    excursion-protection RAM (0x39 int32) + coefficient data.
 *    The preset is requested and validated only.
 *
 * What is deliberately NOT done yet (no honest source on my unit):
 *  - applying preset coefficients / DSP setup to the chip
 *  - speaker calibration and any OTP write (vendor calibration
 *    can write OTP; that is one-way and stays out)
 *  - vendor register defaults table (preset-dependent boost/AGC;
 *    applying it without my unit's preset risks the speaker)
 *  - which amp is speaker vs earpiece (unmeasured), supplies
 *    (unmeasured), FS1815 ID value (unmeasured)
 * Until the preset is applied, hw_params still fails with
 * -ENOSYS after programming rate/format, rather than pretending
 * to play. Measured on my unit: fs1815@34/@35 on i2c4, reset
 * gpio64/gpio72, no interrupt. Not Awinic AW882xx.
 */
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>

#define FS16XX_STATUS_REG	0x00
#define FS16XX_ID_REG		0x03
#define FS16XX_I2SCTRL_REG	0x04
#define FS16XX_AUDIOCTRL_REG	0x06
#define FS16XX_SYSCTRL_REG	0x09
#define FS16XX_SPKSET_REG	0x0A
#define FS16XX_DIGSTAT_REG	0xBD
#define FS16XX_BSTCTRL_REG	0xC0
#define FS16XX_PLLCTRL3_REG	0xC3
#define FS16XX_PLLCTRL4_REG	0xC4
#define FS16XX_MAX_REGISTER	0xE8

#define FS16XX_I2SCTRL_SR_POS	12
#define FS16XX_I2SCTRL_SR_MSK	0xf000
#define FS16XX_SYSCTRL_PWDN	BIT(0)
#define FS16XX_SYSCTRL_AMPE	BIT(3)
#define FS16XX_PLLCTRL_EN_ALL	(BIT(0) | BIT(1) | BIT(2) | BIT(3))

#define FS16XX_PRESET_VERSION	0x0A01
#define FS16XX_EXCUR_RAM_LEN	0x39

/* Packed on-disk preset header, vendor fs16xx_preset.h. The two
 * trailing pointers exist only in the vendor's in-RAM copy; the
 * file header ends at ts_ctrl. */
struct fs16xx_preset_header {
	__le16 preset_ver;
	char customer_name[32];
	__le64 create_time;
	__le16 data_len;	/* in uint16 words */
	__le16 crc16;
	__le16 tmax;
	__le16 tempr_coef;
	__le16 tempr_sel;
	__le16 spk_set;
	__le16 adp_bst[2];
	__le16 bst_ctrl[2];
	__le16 agc_ctrl[2];
	__le16 agc_thd[2];
	__le16 agc_para[2];
	__le16 agc_mg[2];
	__le16 dac_para1[2];
	__le16 acs_drc[2];
	__le16 acs_drcs[2];
	__le16 acs_drcp[2];
	__le16 ts_ctrl[2];
} __packed;

struct fs16xx {
	struct device *dev;
	struct regmap *regmap;
	struct gpio_desc *reset_gpio;
	unsigned int sysclk;
	bool preset_valid;
};

static const struct regmap_config fs16xx_regmap_config = {
	.reg_bits = 8,
	.val_bits = 16,
	.val_format_endian = REGMAP_ENDIAN_BIG,
	.max_register = FS16XX_MAX_REGISTER,
};

static int fs16xx_power(struct fs16xx *fs, bool on)
{
	int ret;

	if (on) {
		ret = regmap_write(fs->regmap, FS16XX_PLLCTRL4_REG,
				   FS16XX_PLLCTRL_EN_ALL);
		if (ret)
			return ret;
		return regmap_update_bits(fs->regmap, FS16XX_SYSCTRL_REG,
					  FS16XX_SYSCTRL_PWDN |
					  FS16XX_SYSCTRL_AMPE,
					  FS16XX_SYSCTRL_AMPE);
	}
	ret = regmap_update_bits(fs->regmap, FS16XX_SYSCTRL_REG,
				 FS16XX_SYSCTRL_PWDN, FS16XX_SYSCTRL_PWDN);
	if (ret)
		return ret;
	return regmap_write(fs->regmap, FS16XX_PLLCTRL4_REG, 0);
}

static int fs16xx_hw_params(struct snd_pcm_substream *substream,
			    struct snd_pcm_hw_params *params,
			    struct snd_soc_dai *dai)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);
	unsigned int rate_val, ratio;
	int ret;

	switch (params_format(params)) {
	case SNDRV_PCM_FORMAT_S16_LE:
		ret = regmap_write(fs->regmap, FS16XX_PLLCTRL3_REG, 0x04);
		break;
	case SNDRV_PCM_FORMAT_S24_LE:
	case SNDRV_PCM_FORMAT_S24_3LE:
	case SNDRV_PCM_FORMAT_S32_LE:
		ret = regmap_write(fs->regmap, FS16XX_PLLCTRL3_REG, 0x08);
		break;
	default:
		return -EINVAL;
	}
	if (ret)
		return ret;

	switch (params_rate(params)) {
	case 8000:	rate_val = 0; break;
	case 16000:	rate_val = 3; break;
	case 44100:	rate_val = 7; break;
	case 48000:	rate_val = 8; break;
	default:
		return -EINVAL;
	}
	ret = regmap_update_bits(fs->regmap, FS16XX_I2SCTRL_REG,
				 FS16XX_I2SCTRL_SR_MSK,
				 rate_val << FS16XX_I2SCTRL_SR_POS);
	if (ret)
		return ret;

	if (fs->sysclk) {
		ratio = fs->sysclk / params_rate(params);
		if (ratio != 32 && ratio != 48 && ratio != 64)
			return -EINVAL;
	}

	/* Rate/format are programmed, but without the preset
	 * coefficients applied there is no honest playback yet. */
	if (!fs->preset_valid)
		return -ENOSYS;
	return 0;
}

static int fs16xx_mute(struct snd_soc_dai *dai, int mute, int stream)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	return regmap_update_bits(fs->regmap, FS16XX_SYSCTRL_REG,
				  FS16XX_SYSCTRL_AMPE,
				  mute ? 0 : FS16XX_SYSCTRL_AMPE);
}

static int fs16xx_set_sysclk(struct snd_soc_dai *dai, int clk_id,
			     unsigned int freq, int dir)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	fs->sysclk = freq;
	return 0;
}

static int fs16xx_set_fmt(struct snd_soc_dai *dai, unsigned int fmt)
{
	/* Vendor driver: slave mode only. */
	if ((fmt & SND_SOC_DAIFMT_MASTER_MASK) != SND_SOC_DAIFMT_CBC_CFC)
		return -EINVAL;
	return 0;
}

static int fs16xx_startup(struct snd_pcm_substream *substream,
			  struct snd_soc_dai *dai)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	return fs16xx_power(fs, true);
}

static void fs16xx_shutdown(struct snd_pcm_substream *substream,
			    struct snd_soc_dai *dai)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	fs16xx_power(fs, false);
}

static const struct snd_soc_dai_ops fs16xx_dai_ops = {
	.startup = fs16xx_startup,
	.shutdown = fs16xx_shutdown,
	.hw_params = fs16xx_hw_params,
	.mute_stream = fs16xx_mute,
	.set_sysclk = fs16xx_set_sysclk,
	.set_fmt = fs16xx_set_fmt,
};

static struct snd_soc_dai_driver fs16xx_dai = {
	.name = "fs16xx-hifi",
	.playback = {
		.stream_name = "Playback",
		.channels_min = 1,
		.channels_max = 2,
		.rates = SNDRV_PCM_RATE_8000 | SNDRV_PCM_RATE_16000 |
			 SNDRV_PCM_RATE_44100 | SNDRV_PCM_RATE_48000,
		.formats = SNDRV_PCM_FMTBIT_S16_LE |
			   SNDRV_PCM_FMTBIT_S24_LE |
			   SNDRV_PCM_FMTBIT_S24_3LE |
			   SNDRV_PCM_FMTBIT_S32_LE,
	},
	.ops = &fs16xx_dai_ops,
};

static const struct snd_soc_component_driver fs16xx_component = {
	.name = "fs16xx",
	/* TODO: DAPM widgets/routes + controls with preset apply. */
};

/* Validate the preset file exactly as the vendor parser does
 * (version, even data_len, bounds). CRC table lives in the
 * vendor source; checksum verification joins when the preset
 * is actually applied, not before. Nothing is written to the
 * chip here. */
static void fs16xx_preset_check(struct fs16xx *fs, const char *name)
{
	const struct firmware *fw;
	const struct fs16xx_preset_header *hdr;
	size_t need;
	int ret;

	ret = request_firmware(&fw, name, fs->dev);
	if (ret) {
		dev_info(fs->dev, "preset %s not present (%d), audio stays off\n",
			 name, ret);
		return;
	}
	if (fw->size < sizeof(*hdr))
		goto invalid;
	hdr = (const void *)fw->data;
	if (le16_to_cpu(hdr->preset_ver) != FS16XX_PRESET_VERSION)
		goto invalid;
	if (!hdr->data_len || (le16_to_cpu(hdr->data_len) % 2))
		goto invalid;
	need = sizeof(*hdr) + FS16XX_EXCUR_RAM_LEN * sizeof(__le32) +
	       le16_to_cpu(hdr->data_len) * sizeof(__le16);
	if (fw->size < need)
		goto invalid;
	dev_info(fs->dev,
		 "preset %s valid: customer=%.32s data_len=%u crc=0x%04x (not applied yet)\n",
		 name, hdr->customer_name, le16_to_cpu(hdr->data_len),
		 le16_to_cpu(hdr->crc16));
	release_firmware(fw);
	return;
invalid:
	dev_warn(fs->dev, "preset %s invalid, audio stays off\n", name);
	release_firmware(fw);
}

static int fs16xx_probe(struct i2c_client *client)
{
	struct fs16xx *fs;
	unsigned int id;
	int ret;

	fs = devm_kzalloc(&client->dev, sizeof(*fs), GFP_KERNEL);
	if (!fs)
		return -ENOMEM;
	fs->dev = &client->dev;
	fs->sysclk = 1536000; /* vendor SYS_CLK_DEFAULT */

	fs->regmap = devm_regmap_init_i2c(client, &fs16xx_regmap_config);
	if (IS_ERR(fs->regmap))
		return PTR_ERR(fs->regmap);

	fs->reset_gpio = devm_gpiod_get_optional(&client->dev, "reset",
						 GPIOD_OUT_LOW);
	if (IS_ERR(fs->reset_gpio))
		return PTR_ERR(fs->reset_gpio);

	i2c_set_clientdata(client, fs);

	ret = regmap_read(fs->regmap, FS16XX_ID_REG, &id);
	if (ret)
		dev_warn(&client->dev, "ID read failed (%d)\n", ret);
	else
		dev_info(&client->dev,
			 "fs16xx at 0x%02x ID=0x%04x (FS1815 value unmeasured)\n",
			 client->addr, id);

	fs16xx_preset_check(fs, client->addr == 0x34 ?
			    "fs1801_left.preset" : "fs1801_right.preset");

	return devm_snd_soc_register_component(&client->dev,
					       &fs16xx_component,
					       &fs16xx_dai, 1);
}

static const struct of_device_id fs16xx_of_match[] = {
	{ .compatible = "foursemi,fs16xx" },
	{ }
};
MODULE_DEVICE_TABLE(of, fs16xx_of_match);

static struct i2c_driver fs16xx_driver = {
	.driver = {
		.name = "fs16xx",
		.of_match_table = fs16xx_of_match,
	},
	.probe = fs16xx_probe,
};
module_i2c_driver(fs16xx_driver);

MODULE_DESCRIPTION("FourSemi FS16xx smart PA (draft, preset not applied)");
MODULE_LICENSE("GPL");
