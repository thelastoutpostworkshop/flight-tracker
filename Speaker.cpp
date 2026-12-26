#include "Speaker.h"
#include <Arduino.h>
#include <driver/i2s_std.h>

namespace tracker {
bool chirp() {
  static i2s_chan_handle_t tx=nullptr;
  if (!tx) {
    i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
    channel.dma_desc_num=4;
    channel.dma_frame_num=256;
    channel.auto_clear_after_cb=true;
    i2s_std_config_t cfg={
      .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000),
      .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
      .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=GPIO_NUM_42,.ws=GPIO_NUM_2,.dout=GPIO_NUM_41,.din=I2S_GPIO_UNUSED}
    };
    if (i2s_new_channel(&channel,&tx,nullptr)!=ESP_OK) return false;
    if (i2s_channel_init_std_mode(tx,&cfg)!=ESP_OK || i2s_channel_enable(tx)!=ESP_OK) {
      i2s_del_channel(tx);
      tx=nullptr;
      return false;
    }
  }
  // Low-level 64 ms chirp with soft ends, clocked out asynchronously.
  static int16_t samples[2048];
  for (int i=0;i<1024;++i) {
    float phase=i*(.27f+.000065f*i);
    int16_t s=int16_t(2100*sinf(phase)*sinf(i*.00306796f));
    samples[i*2]=samples[i*2+1]=s;
  }
  size_t sent=0;
  return i2s_channel_write(tx,samples,sizeof samples,&sent,80)==ESP_OK && sent==sizeof samples;
}
}
