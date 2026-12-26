#include "Speaker.h"
#include "IntroSound.h"
#include <Arduino.h>
#include <driver/i2s_std.h>

namespace tracker {
namespace {
constexpr int frames=256, introBlocks=12;
int16_t samples[2048];
i2s_chan_handle_t tx=nullptr;
uint8_t introVolume=0;
bool playing=false, pending=false;
int nextFrame=0;

void fillIntroBlock(bool fade=false) {
  for (int i=0;i<frames;++i) {
    int value=IntroSound::sample(nextFrame+i,introVolume);
    if (fade) value=value*(frames-1-i)/(frames-1);
    samples[2*i]=samples[2*i+1]=int16_t(value);
  }
}

bool beginSpeaker(bool preloadIntro) {
  // Reuse the same clock for alerts and replays. Auto-clear sends zeros
  // between sounds so the amplifier never loses its clock at the last note.
  if (tx) return true;
  i2s_chan_config_t channel=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO,I2S_ROLE_MASTER);
  channel.dma_desc_num=introBlocks;
  channel.dma_frame_num=frames;
  channel.auto_clear_after_cb=true;
  i2s_std_config_t cfg={
    .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(IntroSound::rate),
    .slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
    .gpio_cfg={.mclk=I2S_GPIO_UNUSED,.bclk=GPIO_NUM_42,.ws=GPIO_NUM_2,.dout=GPIO_NUM_41,.din=I2S_GPIO_UNUSED}
  };
  if (i2s_new_channel(&channel,&tx,nullptr)!=ESP_OK) return false;
  if (i2s_channel_init_std_mode(tx,&cfg)!=ESP_OK) {
    i2s_del_channel(tx);
    tx=nullptr;
    return false;
  }
  if (preloadIntro) {
    // Fill 192 ms before starting the clock so the first note and the
    // animation share a timeline even when a display transfer is slow.
    for (int i=0;i<introBlocks;++i) {
      fillIntroBlock();
      size_t loaded=0;
      constexpr size_t bytes=frames*2*sizeof(int16_t);
      if (i2s_channel_preload_data(tx,samples,bytes,&loaded)!=ESP_OK || loaded!=bytes) {
        i2s_del_channel(tx);
        tx=nullptr;
        return false;
      }
      nextFrame+=frames;
    }
  }
  if (i2s_channel_enable(tx)==ESP_OK) return true;
  i2s_del_channel(tx);
  tx=nullptr;
  return false;
}

void closeSpeaker() {
  i2s_channel_disable(tx);
  i2s_del_channel(tx);
  tx=nullptr;
  playing=pending=false;
}
}

bool startIntroSound(uint8_t volume) {
  stopIntroSound();
  if (!volume) return true;
  introVolume=volume;
  nextFrame=0;
  if (!beginSpeaker(true)) return false;
  pending=false;
  playing=true;
  return true;
}

void stopIntroSound() {
  if (!playing) return;
  if (nextFrame<IntroSound::length) {
    // A tap can skip mid-note. Continue the queued audio into a 16 ms
    // fade, waiting at most two blocks for a free DMA buffer.
    fillIntroBlock(true);
    size_t sent=0;
    constexpr size_t bytes=frames*2*sizeof(int16_t);
    if (i2s_channel_write(tx,samples,bytes,&sent,32)!=ESP_OK || sent!=bytes)
      closeSpeaker();
  }
  playing=pending=false;
  Serial.printf("[intro] Cabin welcome queued %d/%d samples\n",
                nextFrame<IntroSound::length?nextFrame:IntroSound::length,IntroSound::length);
}

void tickIntroSound(uint32_t elapsedMs) {
  if (!playing) return;
  if (elapsedMs>=IntroSound::endMs) { stopIntroSound(); return; }
  // Only advance on accepted blocks. The final partial block is padded
  // with silence by IntroSound::source().
  while (nextFrame<IntroSound::length) {
    if (!pending) {
      fillIntroBlock();
      pending=true;
    }
    size_t sent=0;
    constexpr size_t bytes=frames*2*sizeof(int16_t);
    esp_err_t result=i2s_channel_write(tx,samples,bytes,&sent,0);
    if (result==ESP_ERR_TIMEOUT && !sent) return; // Retry this block next tick.
    if (result!=ESP_OK || sent!=bytes) { closeSpeaker(); return; }
    nextFrame+=frames;
    pending=false;
  }
}

static bool sendTone(size_t count) {
  size_t sent=0,bytes=count*2*sizeof(int16_t);
  if (i2s_channel_write(tx,samples,bytes,&sent,80)==ESP_OK && sent==bytes) return true;
  closeSpeaker();
  return false;
}

bool playConfirmation(uint8_t volume) {
  if (!volume || playing) return true;
  if (!beginSpeaker(false)) return false;
  static_assert(ConfirmationSound::length*2<=sizeof samples/sizeof *samples);
  for (int i=0;i<ConfirmationSound::length;++i)
    samples[i*2]=samples[i*2+1]=ConfirmationSound::sample(i,volume);
  return sendTone(ConfirmationSound::length);
}

bool chirp(uint8_t volume) {
  if (!volume) return true;
  stopIntroSound();
  if (!beginSpeaker(false)) return false;
  // Low-level 64 ms chirp with soft ends, clocked out asynchronously.
  for (int i=0;i<1024;++i) {
    float phase=i*(.27f+.000065f*i);
    int16_t s=int16_t(2100*sinf(phase)*sinf(i*.00306796f));
    samples[i*2]=samples[i*2+1]=speakerSample(s,volume,false);
  }
  return sendTone(1024);
}
}
