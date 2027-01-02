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
 *  - power/mute in that source: PLLCTRL4 (0xC4), SYSCTRL
 *    (0x09) PWDN/AMPE. NOTE the FS1815 .fsm start-up audited
 *    later uses a different map (PWRCTRL 0x10, SYSCTRL 0x11)
 *    and that is what power/mute below actually write; the
 *    0x04/0x06/0xC3 fields (rate, volume, format) still come
 *    from the fs16xx map and are unproven on FS1815 silicon.
 *  - preset firmware: fs1801_left.preset / fs1801_right.preset,
 *    packed header, version 0x0A01, CRC16 over header fields +
 *    excursion-protection RAM (0x39 int32) + coefficient data.
 *    (Superseded on my unit by the .fsm container below.)
 *
 * What is deliberately NOT done yet (no honest source on my unit):
 *  - applying preset coefficients / DSP setup to the chip
 *  - speaker calibration and any OTP write (vendor calibration
 *    can write OTP; that is one-way and stays out)
 *  - vendor register defaults table (preset-dependent boost/AGC;
 *    applying it without my unit's preset risks the speaker)
 *  - which amp is speaker vs earpiece (unmeasured), supplies
 *    (unmeasured), FS1815 ID value (unmeasured)
 * Until clock routing is measured, hw_params still fails with
 * -ENOSYS (rate/format validated and stored only, applied
 * after the .fsm tables in DAPM PRE_PMU), rather than
 * pretending to play. Measured on my unit: fs1815@34/@35 on i2c4, reset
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
 * and, since the vendor start-up sequence was audited
 * (2026-12-27), applies its reg_common + MUSIC scene tables
 * in DAPM PRE_PMU. Playback still stays -ENOSYS. Stock
 * audio XML extracted from my unit (2026-12-28) shows the
 * speaker/handset backend is the internal codec
 * (RX_CDC_DMA_RX_0, 96 kHz S24_LE) with a single FSM_Scene
 * control (speaker 0, handset 15) and analog EAR_RDAC /
 * AUX_RDAC outputs -- no speaker/handset device uses
 * PRI_MI2S_RX, so the inherited MI2S link/BCLK is not the
 * measured amp path. Which address is EAR-fed vs AUX-fed
 * and the amp clock itself remain unmeasured.
 */
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <sound/pcm_params.h>
#include <sound/soc.h>

#define FS16XX_STATUS_REG	0x00
#define FS1815_ID_REG		0x01
#define FS1815_CHIPINI_REG	0x0E
#define FS1815_PWRCTRL_REG	0x10
#define FS1815_SYSCTRL_REG	0x11
#define FS1815_SPKCOEF_REG	0x14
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
	/* hw_params only validates and stores these; the register
	 * writes happen in DAPM PRE_PMU after the .fsm tables,
	 * because fsm_apply resets the chip and would wipe any
	 * rate/format programmed earlier. Playback still returns
	 * -ENOSYS (clock routing unmeasured), so a failed
	 * hw_params must not leave half-programmed registers. */
	unsigned int rate_val;
	unsigned int pll_val;
	bool params_valid;
	u16 addr;
	bool preset_valid;
	bool tables_applied;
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
		ret = regmap_write(fs->regmap, FS1815_SYSCTRL_REG, 0x008F);
		if (ret)
			return ret;
		ret = regmap_write(fs->regmap, FS1815_PWRCTRL_REG, 0x0000);
		if (!ret)
			msleep(10);
		return ret;
	}
	ret = regmap_write(fs->regmap, FS1815_PWRCTRL_REG, 0x0001);
	if (!ret)
		ret = regmap_write(fs->regmap, FS1815_SYSCTRL_REG, 0x0000);
	msleep(10);
	return ret;
}

static int fs16xx_hw_params(struct snd_pcm_substream *substream,
			    struct snd_pcm_hw_params *params,
			    struct snd_soc_dai *dai)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);
	unsigned int rate_val, pll_val, ratio;

	/* Validate everything (including the bclk/ws ratio the
	 * vendor checks only after writing registers) before
	 * storing anything, and write no registers here: the
	 * DAPM PRE_PMU path applies them after the .fsm tables,
	 * whose reset sequence would otherwise erase them. */
	switch (params_format(params)) {
	case SNDRV_PCM_FORMAT_S16_LE:
		pll_val = 0x04;
		break;
	case SNDRV_PCM_FORMAT_S24_LE:
	case SNDRV_PCM_FORMAT_S24_3LE:
	case SNDRV_PCM_FORMAT_S32_LE:
		pll_val = 0x08;
		break;
	default:
		return -EINVAL;
	}

	switch (params_rate(params)) {
	case 8000:	rate_val = 0; break;
	case 16000:	rate_val = 3; break;
	case 44100:	rate_val = 7; break;
	case 48000:	rate_val = 8; break;
	default:
		return -EINVAL;
	}

	if (!fs->sysclk)
		return -EINVAL;
	ratio = fs->sysclk / params_rate(params);
	if (ratio != 32 && ratio != 48 && ratio != 64)
		return -EINVAL;

	fs->rate_val = rate_val;
	fs->pll_val = pll_val;
	fs->params_valid = true;

	/* Stock XML (2026-12-28): speaker/handset run on the
	 * internal-codec backend RX_CDC_DMA_RX_0 at 96 kHz
	 * S24_LE with FSM_Scene control, not on PRI_MI2S_RX.
	 * The amp clock/feed is still unmeasured and no audio
	 * has been heard: no honest playback yet. */
	return -ENOSYS;
}

static int fs16xx_apply_params(struct fs16xx *fs)
{
	int ret;

	if (!fs->params_valid)
		return 0;
	ret = regmap_write(fs->regmap, FS16XX_PLLCTRL3_REG, fs->pll_val);
	if (ret)
		return ret;
	return regmap_update_bits(fs->regmap, FS16XX_I2SCTRL_REG,
				  FS16XX_I2SCTRL_SR_MSK,
				  fs->rate_val << FS16XX_I2SCTRL_SR_POS);
}

static int fs16xx_mute(struct snd_soc_dai *dai, int mute, int stream)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	return regmap_update_bits(fs->regmap, FS1815_SYSCTRL_REG,
				  BIT(7), mute ? 0 : BIT(7));
}

static int fs16xx_set_sysclk(struct snd_soc_dai *dai, int clk_id,
			     unsigned int freq, int dir)
{
	struct fs16xx *fs = snd_soc_component_get_drvdata(dai->component);

	/* Slave amp: it consumes BCLK/WS, it never drives them.
	 * The machine driver now sets this explicitly to the
	 * same MI2S BCLK it programs on the CPU DAI, instead of
	 * relying on the probe-time default coinciding with it. */
	if (dir != SND_SOC_CLOCK_IN || !freq)
		return -EINVAL;
	fs->sysclk = freq;
	return 0;
}

static int fs16xx_set_fmt(struct snd_soc_dai *dai, unsigned int fmt)
{
	/* Vendor driver: slave mode only, I2S format. Reject
	 * anything else instead of silently accepting a format
	 * the .fsm tables were not audited for. */
	if ((fmt & SND_SOC_DAIFMT_MASTER_MASK) != SND_SOC_DAIFMT_CBC_CFC)
		return -EINVAL;
	if ((fmt & SND_SOC_DAIFMT_FORMAT_MASK) != SND_SOC_DAIFMT_I2S)
		return -EINVAL;
	return 0;
}

static int fs16xx_fsm_apply(struct fs16xx *fs, u16 addr);

/*
 * DAPM owns power now: the Amp widget event applies this amp's
 * .fsm tables and powers the chip on PRE_PMU, and powers it
 * down on POST_PMD. Startup/shutdown no longer touch power, so
 * an idle card leaves both amps off.
 */
static int fs16xx_dapm_event(struct snd_soc_dapm_widget *w,
			     struct snd_kcontrol *kcontrol, int event)
{
	struct snd_soc_component *component =
		snd_soc_dapm_to_component(w->dapm);
	struct fs16xx *fs = snd_soc_component_get_drvdata(component);
	int ret;

	switch (event) {
	case SND_SOC_DAPM_PRE_PMU:
		ret = fs16xx_fsm_apply(fs, fs->addr);
		if (ret)
			return ret;
		/* Rate/format after the tables: fsm_apply resets
		 * the chip, so programming them in hw_params
		 * (the vendor order, without a table reset in
		 * between) would be erased before power-on. */
		ret = fs16xx_apply_params(fs);
		if (ret)
			return ret;
		return fs16xx_power(fs, true);
	case SND_SOC_DAPM_POST_PMD:
		fs16xx_power(fs, false);
		if (fs->reset_gpio)
			gpiod_set_value_cansleep(fs->reset_gpio, 0);
		fs->tables_applied = false;
		return 0;
	default:
		return 0;
	}
}

static const struct snd_soc_dapm_widget fs16xx_dapm_widgets[] = {
	SND_SOC_DAPM_AIF_IN("AIF", "Playback", 0, SND_SOC_NOPM, 0, 0),
	SND_SOC_DAPM_PGA_E("Amp", SND_SOC_NOPM, 0, 0, NULL, 0,
			   fs16xx_dapm_event,
			   SND_SOC_DAPM_PRE_PMU | SND_SOC_DAPM_POST_PMD),
	/* Neutral name: which amp (0x34/0x35) drives the speaker
	 * and which the earpiece is unmeasured, so neither widget
	 * may claim "Speaker". The DTS sound-name-prefix
	 * (Amp34/Amp35) tells the two instances apart. */
	SND_SOC_DAPM_OUTPUT("Output"),
};

static const struct snd_soc_dapm_route fs16xx_dapm_routes[] = {
	{ "Amp", NULL, "AIF" },
	{ "Output", NULL, "Amp" },
};

static const struct snd_soc_dai_ops fs16xx_dai_ops = {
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

/* Volume field from the vendor register header: AUDIOCTRL
 * (0x06) VOL at pos 8, len 8. Its scale/direction and the
 * safe maximum on this speaker are unmeasured, so the
 * control is capped at a quarter of the field (64/255) and
 * nothing writes it at probe: the fsm tables' own value
 * stands until a measured level replaces the cap. */
static const struct snd_kcontrol_new fs16xx_controls[] = {
	SOC_SINGLE("Playback Volume", FS16XX_AUDIOCTRL_REG, 8, 64, 0),
};

static const struct snd_soc_component_driver fs16xx_component = {
	.name = "fs16xx",
	.controls = fs16xx_controls,
	.num_controls = ARRAY_SIZE(fs16xx_controls),
	.dapm_widgets = fs16xx_dapm_widgets,
	.num_dapm_widgets = ARRAY_SIZE(fs16xx_dapm_widgets),
	.dapm_routes = fs16xx_dapm_routes,
	.num_dapm_routes = ARRAY_SIZE(fs16xx_dapm_routes),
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
 * index. Nothing is written to the chip here; the tables
 * are applied later in DAPM PRE_PMU, and
 * playback stays -ENOSYS. */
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
			 "fs1815.fsm valid for 0x%02x: project=%.8s customer=%.8s (tables applied at DAPM power-up)\n",
			 addr, dev->project, dev->customer);
		release_firmware(fw);
		return;
	}
invalid:
	dev_warn(fs->dev, "fs1815.fsm invalid/no section for 0x%02x, audio stays off\n",
		 addr);
	release_firmware(fw);
}

/* Vendor reg_unit: addr[7:0], pos[11:8], len[15:12], value.
 * pos==0xF is a pseudo-entry: len 1 = delay ms, len 2 = wait
 * for bits (value packs val[7:0], pos[11:8], len[15:12]).
 * No OTP/calibration entry is ever applied here. */
static int fs16xx_apply_unit(struct fs16xx *fs, u16 head, u16 value)
{
	unsigned int addr = head & 0xff;
	unsigned int pos = (head >> 8) & 0xf;
	unsigned int len = head >> 12;
	unsigned int mask, val;
	int i, ret;

	if (pos == 0xf) {
		if (len == 1) {
			if (value > 100)
				return -EINVAL;
			msleep(value);
			return 0;
		}
		if (len != 2 || addr > FS16XX_MAX_REGISTER)
			return -EINVAL;
		mask = ((1U << (((value >> 12) & 0xf) + 1)) - 1) <<
		       ((value >> 8) & 0xf);
		for (i = 0; i < 35; i++) {
			msleep(1);
			ret = regmap_read(fs->regmap, addr, &val);
			if (ret)
				return ret;
			if ((val & mask) == ((value & 0xff) <<
					     ((value >> 8) & 0xf) & mask))
				return 0;
		}
		return -ETIMEDOUT;
	}
	if (addr > FS16XX_MAX_REGISTER || pos + len > 15)
		return -EINVAL;
	if (pos == 0 && len == 15)
		return regmap_write(fs->regmap, addr, value);
	mask = ((1U << (len + 1)) - 1) << pos;
	return regmap_update_bits(fs->regmap, addr, mask, value << pos);
}

static int fs16xx_fsm_apply(struct fs16xx *fs, u16 addr)
{
	const struct firmware *fw;
	const struct fs16xx_fsm_header *hdr;
	const struct fs16xx_fsm_index *index;
	const struct fs16xx_fsm_dev_list *dev = NULL;
	const u8 *common = NULL, *scenes = NULL, *spk = NULL;
	size_t common_len = 0, scenes_len = 0, spk_len = 0;
	unsigned int val;
	int ret, i, j;

	if (fs->tables_applied)
		return 0;
	ret = request_firmware(&fw, "fs1815.fsm", fs->dev);
	if (ret)
		return ret;
	if (fw->size < sizeof(*hdr))
		goto invalid;
	hdr = (const void *)fw->data;
	if (le16_to_cpu(hdr->size) != fw->size ||
	    fs16xx_fsm_crc16(fw->data + offsetof(struct fs16xx_fsm_header, ndev),
			     fw->size - offsetof(struct fs16xx_fsm_header, ndev)) !=
	    le16_to_cpu(hdr->crc16))
		goto invalid;
	index = (const void *)(fw->data + sizeof(*hdr));
	if (sizeof(*hdr) + le16_to_cpu(hdr->ndev) * sizeof(*index) > fw->size)
		goto invalid;
	for (i = 0; i < le16_to_cpu(hdr->ndev); i++) {
		size_t off = le16_to_cpu(index[i].offset);

		if (le16_to_cpu(index[i].type) != 0)
			continue;
		if (off + sizeof(*dev) > fw->size)
			goto invalid;
		dev = (const void *)(fw->data + off);
		if (le16_to_cpu(dev->addr) == addr)
			break;
		dev = NULL;
	}
	if (!dev)
		goto invalid;
	{
		size_t off = (const u8 *)dev - fw->data;
		size_t dev_end = off + le16_to_cpu(dev->data_len) * 2;

		if (dev_end > fw->size ||
		    off + sizeof(*dev) + le16_to_cpu(dev->len) * sizeof(*index) > dev_end)
			goto invalid;
		for (j = 0; j < le16_to_cpu(dev->len); j++) {
			size_t eoff = off + sizeof(*dev) +
				      le16_to_cpu(dev->index[j].offset);
			u16 type = le16_to_cpu(dev->index[j].type);
			u16 count;

			if (eoff + sizeof(__le16) > dev_end)
				goto invalid;
			count = le16_to_cpu(*(const __le16 *)(fw->data + eoff));
			switch (type) {
			case 1: /* spk_info: count u16 values */
				if (eoff + 2 + count * 2 > dev_end || count < 2)
					goto invalid;
				spk = fw->data + eoff; spk_len = count;
				break;
			case 2: /* reg_common: count reg_units */
				if (eoff + 2 + count * 4 > dev_end)
					goto invalid;
				common = fw->data + eoff; common_len = count;
				break;
			case 3: /* reg_scenes: count scene+reg_unit */
				if (eoff + 2 + count * 6 > dev_end)
					goto invalid;
				scenes = fw->data + eoff; scenes_len = count;
				break;
			default: /* EQ/stereo/excursion/calibration: refuse */
				goto invalid;
			}
		}
	}
	if (!spk || !common || !scenes)
		goto invalid;

	/* Vendor start-up (fsm_i2c.c fsm_ext_reset + fs1815.c
	 * fs1815_i2c_reset/reg_init): GPIO reset, soft reset with
	 * CHIPINI ready poll, SPKCOEF from spk_info tcoef, then
	 * reg_common, then MUSIC scene. Volume/OTP/calibration
	 * from the vendor flow are deliberately not applied. */
	if (fs->reset_gpio) {
		gpiod_set_value_cansleep(fs->reset_gpio, 0);
		msleep(10);
		gpiod_set_value_cansleep(fs->reset_gpio, 1);
		msleep(1);
	}
	for (i = 0; i < 5; i++) {
		regmap_write(fs->regmap, FS1815_PWRCTRL_REG, 0x0002);
		regmap_read(fs->regmap, FS1815_PWRCTRL_REG, &val);
		msleep(15);
		ret = regmap_write(fs->regmap, FS1815_PWRCTRL_REG, 0x0001);
		if (!ret)
			ret = regmap_read(fs->regmap, FS1815_CHIPINI_REG, &val);
		if (!ret && (val == 0x0003 || val == 0x0300))
			break;
	}
	if (i == 5) {
		ret = -ETIMEDOUT;
		goto out;
	}
	ret = regmap_write(fs->regmap, FS1815_SPKCOEF_REG,
			   le16_to_cpu(*(const __le16 *)(spk + 2 + 2)) << 1);
	if (ret)
		goto out;
	for (j = 0; j < common_len; j++) {
		ret = fs16xx_apply_unit(fs,
			le16_to_cpu(*(const __le16 *)(common + 2 + j * 4)),
			le16_to_cpu(*(const __le16 *)(common + 4 + j * 4)));
		if (ret)
			goto out;
	}
	for (j = 0; j < scenes_len; j++) {
		u16 scene = le16_to_cpu(*(const __le16 *)(scenes + 2 + j * 6));

		if (!(scene & BIT(0))) /* MUSIC only */
			continue;
		ret = fs16xx_apply_unit(fs,
			le16_to_cpu(*(const __le16 *)(scenes + 4 + j * 6)),
			le16_to_cpu(*(const __le16 *)(scenes + 6 + j * 6)));
		if (ret)
			goto out;
	}
	fs->tables_applied = true;
	fs->preset_valid = true;
	dev_info(fs->dev, "fs1815.fsm tables applied (common=%zu music scene), audio still -ENOSYS\n",
		 common_len);
out:
	release_firmware(fw);
	return ret;
invalid:
	release_firmware(fw);
	return -EINVAL;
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
	fs->addr = client->addr;
	/* No sysclk default: the old 1536000 (48000*32) was
	 * inherited from the sibling/machine driver and the
	 * stock XML contradicts it (internal-codec backend at
	 * 96 kHz S24_LE, no MI2S speaker/handset path). Zero
	 * means unknown; hw_params refuses until a measured
	 * clock is set explicitly. */
	fs->sysclk = 0;

	fs->regmap = devm_regmap_init_i2c(client, &fs16xx_regmap_config);
	if (IS_ERR(fs->regmap))
		return PTR_ERR(fs->regmap);

	fs->reset_gpio = devm_gpiod_get_optional(&client->dev, "reset",
						 GPIOD_OUT_LOW);
	if (IS_ERR(fs->reset_gpio))
		return PTR_ERR(fs->reset_gpio);

	i2c_set_clientdata(client, fs);

	/* The reset GPIO was requested asserted (OUT_LOW);
	 * reading the ID while the chip is held in reset can
	 * only fail or return garbage. Release it the vendor
	 * way (0 for 10 ms, then 1) before touching the chip,
	 * then re-assert so an idle card leaves the amp off
	 * until DAPM PRE_PMU runs the full start-up. */
	if (fs->reset_gpio) {
		msleep(10);
		gpiod_set_value_cansleep(fs->reset_gpio, 1);
		msleep(1);
	}
	ret = regmap_read(fs->regmap, FS1815_ID_REG, &id);
	if (ret)
		dev_warn(&client->dev, "ID read failed (%d)\n", ret);
	else
		dev_info(&client->dev,
			 "fs16xx at 0x%02x ID=0x%04x (FS1815 value unmeasured)\n",
			 client->addr, id);
	if (fs->reset_gpio)
		gpiod_set_value_cansleep(fs->reset_gpio, 0);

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

MODULE_DESCRIPTION("FourSemi FS16xx smart PA (draft, playback unproven)");
MODULE_LICENSE("GPL");
