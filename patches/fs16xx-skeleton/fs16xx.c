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
 *
 * Unit firmware measured 2026-12-27: a single fs1815.fsm
 * (1684 bytes) in /vendor/firmware. It is NOT the fs1801
 * preset format above; it is the newer FourSemi .fsm
 * container, audited the same day from the published vendor
 * fs1815 driver (LineageOS/android_kernel_motorola_sm6375,
 * techpack/audio/asoc/codecs/fs1815/: fsm-dev.h layout,
 * fsm_core.c fsm_parse_preset/fsm_calc_checksum) and
 * cross-checked against the community parser in
 * xushengfeng/redmi_pad_se_xun_linux (fsm-preset.py).
 * Validated sandboxed against my unit's file: header size
 * matches, CRC16 (poly 0xA001, from hdr.ndev) matches, two
 * dev_list sections project "K6A" customer "xiaomi" at
 * 0x34/0x35, each with spk_info(17), reg_common(18) and
 * reg_scenes(121/99) entries, no EQ/excursion entries.
 * The parser below validates and selects this amp's section
 * only; applying its register tables still needs the vendor
 * start-up sequence audited, so playback stays -ENOSYS.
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

/* .fsm container, vendor fsm-dev.h (packed, little-endian).
 * preset_file: header, then fsm_index[ndev] of dev_list offsets
 * (absolute). dev_list: fixed part, then fsm_index[len] whose
 * offsets are relative to that index array. Entry types:
 * 0 dev_info, 1 spk_info, 2 reg_common, 3 reg_scenes,
 * 4 preset_eq, 5 stereo_coef, 6 excer_ram. */
struct fs16xx_fsm_index {
	__le16 offset;
	__le16 type;
} __packed;

struct fs16xx_fsm_header {
	__le16 version;
	char customer[8];
	char project[8];
	__le32 date;
	__le16 size;
	__le16 crc16;
	__le16 ndev;
} __packed;

struct fs16xx_fsm_dev_list {
	__le16 preset_ver;
	char project[8];
	char customer[8];
	__le32 date;
	__le16 data_len;
	__le16 crc16;
	__le16 len;
	__le16 bus;
	__le16 addr;
	__le16 dev_type;
	__le16 npreset;
	__le16 reg_scenes;
	__le16 eq_scenes;
	struct fs16xx_fsm_index index[];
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

/* Vendor checksum: CRC16 poly 0xA001, init 0, over the file
 * from hdr.ndev to the end (fsm_core.c fsm_calc_checksum). */
static u16 fs16xx_fsm_crc16(const u8 *data, size_t len)
{
	u16 crc = 0;
	size_t i;
	int bit;

	for (i = 0; i < len; i++) {
		crc ^= data[i];
		for (bit = 0; bit < 8; bit++)
			crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
	}
	return crc;
}

/* Validate fs1815.fsm as the vendor parser does (hdr.size,
 * CRC16) plus bounds the vendor trusts, then select the
 * dev_list whose addr matches this amp and check its entry
 * index. Nothing is written to the chip here; applying the
 * register tables is a separate, not-yet-audited step, so
 * preset_valid stays false and playback stays -ENOSYS. */
static void fs16xx_fsm_check(struct fs16xx *fs, u16 addr)
{
	const struct firmware *fw;
	const struct fs16xx_fsm_header *hdr;
	const struct fs16xx_fsm_index *index;
	int ret, i, j;

	ret = request_firmware(&fw, "fs1815.fsm", fs->dev);
	if (ret) {
		dev_info(fs->dev, "fs1815.fsm not present (%d), audio stays off\n",
			 ret);
		return;
	}
	if (fw->size < sizeof(*hdr))
		goto invalid;
	hdr = (const void *)fw->data;
	if (le16_to_cpu(hdr->size) != fw->size)
		goto invalid;
	if (fs16xx_fsm_crc16(fw->data + offsetof(struct fs16xx_fsm_header,
						 ndev),
			     fw->size - offsetof(struct fs16xx_fsm_header,
						 ndev)) !=
	    le16_to_cpu(hdr->crc16))
		goto invalid;
	index = (const void *)(fw->data + sizeof(*hdr));
	if (sizeof(*hdr) + le16_to_cpu(hdr->ndev) * sizeof(*index) > fw->size)
		goto invalid;
	for (i = 0; i < le16_to_cpu(hdr->ndev); i++) {
		const struct fs16xx_fsm_dev_list *dev;
		size_t off = le16_to_cpu(index[i].offset);

		if (le16_to_cpu(index[i].type) != 0)
			continue;
		if (off + sizeof(*dev) > fw->size)
			goto invalid;
		dev = (const void *)(fw->data + off);
		if (le16_to_cpu(dev->addr) != addr)
			continue;
		if (off + sizeof(*dev) +
		    le16_to_cpu(dev->len) * sizeof(*index) > fw->size)
			goto invalid;
		for (j = 0; j < le16_to_cpu(dev->len); j++) {
			size_t eoff = off + sizeof(*dev) +
				      le16_to_cpu(dev->index[j].offset);

			if (eoff + sizeof(__le16) > fw->size)
				goto invalid;
			dev_info(fs->dev,
				 "fsm entry type=%u count=%u\n",
				 le16_to_cpu(dev->index[j].type),
				 le16_to_cpu(*(const __le16 *)(fw->data + eoff)));
		}
		dev_info(fs->dev,
			 "fs1815.fsm valid for 0x%02x: project=%.8s customer=%.8s (tables not applied yet)\n",
			 addr, dev->project, dev->customer);
		release_firmware(fw);
		return;
	}
invalid:
	dev_warn(fs->dev, "fs1815.fsm invalid/no section for 0x%02x, audio stays off\n",
		 addr);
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

	fs16xx_fsm_check(fs, client->addr);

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
