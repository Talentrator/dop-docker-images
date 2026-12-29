// The ESP32-S3-BOX-3's audio: plays a 1 kHz tone on the speaker while recording the microphones,
// and prints the mic level in silence and during the tone.
//
//   I2C  SDA GPIO8, SCL GPIO18: ES8311 speaker codec at 0x18, ES7210 microphone ADC at 0x40
//   I2S  MCLK GPIO2, BCLK GPIO17, LRCK GPIO45, DOUT GPIO15 (to the ES8311), DIN GPIO16 (from the ES7210)
//   GPIO46 high enables the speaker amplifier (the ES8311 driver does it)
// The Mute button on top cuts the microphones in hardware: GPIO1 reads low while they are muted.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"

#define PIN_SDA   8
#define PIN_SCL   18
#define PIN_MCLK  2
#define PIN_BCLK  17
#define PIN_LRCK  45
#define PIN_DOUT  15
#define PIN_DIN   16
#define PIN_AMP   46
#define RATE      16000

static i2c_master_bus_handle_t bus;

static int16_t buf[RATE / 10 * 2];  // 100 ms of 16-bit stereo

// RMS of the left (microphone) channel over `ms` of recording
static float record_rms(esp_codec_dev_handle_t dev, int ms)
{
    double sum = 0; long n = 0;
    for (int t = 0; t < ms; t += 100) {
        ESP_ERROR_CHECK(esp_codec_dev_read(dev, buf, sizeof buf));
        for (int i = 0; i < RATE / 10; i++) { double s = buf[2 * i]; sum += s * s; n++; }
    }
    return sqrtf(sum / n);
}

static void tone_task(void *arg)
{
    esp_codec_dev_handle_t dev = arg;
    static int16_t out[RATE / 10 * 2];
    for (int i = 0; i < RATE / 10; i++)
        out[2 * i] = out[2 * i + 1] = (int16_t)(8000 * sinf(2 * M_PI * 1000 * i / RATE));
    for (int k = 0; k < 15; k++) esp_codec_dev_write(dev, out, sizeof out);   // 1.5 s
    vTaskDelete(NULL);
}

void app_main(void)
{
    i2c_master_bus_config_t bc = { .i2c_port = I2C_NUM_1, .sda_io_num = PIN_SDA, .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bc, &bus));

    i2s_chan_handle_t tx, rx;
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    cc.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&cc, &tx, &rx));
    i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = PIN_MCLK, .bclk = PIN_BCLK, .ws = PIN_LRCK, .dout = PIN_DOUT, .din = PIN_DIN },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx, &sc));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx, &sc));
    ESP_ERROR_CHECK(i2s_channel_enable(tx));
    ESP_ERROR_CHECK(i2s_channel_enable(rx));

    audio_codec_i2s_cfg_t is = { .port = I2S_NUM_0, .rx_handle = rx, .tx_handle = tx };
    const audio_codec_data_if_t *data = audio_codec_new_i2s_data(&is);
    esp_codec_dev_sample_info_t fs = { .sample_rate = RATE, .channel = 2, .bits_per_sample = 16 };

    audio_codec_i2c_cfg_t spk_i2c = { .port = I2C_NUM_1, .addr = ES8311_CODEC_DEFAULT_ADDR, .bus_handle = bus };
    es8311_codec_cfg_t ec = {
        .ctrl_if = audio_codec_new_i2c_ctrl(&spk_i2c),
        .gpio_if = audio_codec_new_gpio(),
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = PIN_AMP,
        .use_mclk = true,
        .hw_gain = { .pa_voltage = 5.0, .codec_dac_voltage = 3.3 },
    };
    esp_codec_dev_cfg_t spk_cfg = { .dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = es8311_codec_new(&ec), .data_if = data };
    esp_codec_dev_handle_t spk = esp_codec_dev_new(&spk_cfg);

    audio_codec_i2c_cfg_t mic_i2c = { .port = I2C_NUM_1, .addr = ES7210_CODEC_DEFAULT_ADDR, .bus_handle = bus };
    es7210_codec_cfg_t mc = { .ctrl_if = audio_codec_new_i2c_ctrl(&mic_i2c) };
    esp_codec_dev_cfg_t mic_cfg = { .dev_type = ESP_CODEC_DEV_TYPE_IN, .codec_if = es7210_codec_new(&mc), .data_if = data };
    esp_codec_dev_handle_t mic = esp_codec_dev_new(&mic_cfg);

    ESP_ERROR_CHECK(esp_codec_dev_open(spk, &fs) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(esp_codec_dev_open(mic, &fs) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL);
    esp_codec_dev_set_out_vol(spk, 60);
    esp_codec_dev_set_in_gain(mic, 30.0);

    printf("audio ready\n");
    record_rms(mic, 300);                         // let the ADC settle
    float quiet = record_rms(mic, 500);
    xTaskCreate(tone_task, "tone", 4096, spk, 5, NULL);
    vTaskDelay(pdMS_TO_TICKS(300));
    float tone = record_rms(mic, 800);
    printf("mic rms: silence %.0f, 1 kHz tone %.0f\n", quiet, tone);
    printf(tone > 4 * quiet + 100 ? "audio loopback OK\n" : "audio loopback FAIL\n");
}
