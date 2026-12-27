#include "Photos.h"
#include <cstring>

// Decode all scans of progressive JPEGs. Keep the decoder and its working
// buffers off the display task and the ESP32's small internal heap.
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#define STBI_MALLOC(n) heap_caps_malloc((n),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define STBI_REALLOC(p,n) heap_caps_realloc((p),(n),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define STBI_FREE(p) heap_caps_free(p)
#endif
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STBI_MAX_DIMENSIONS 640
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "src/third_party/stb_image.h"
#pragma GCC diagnostic pop

namespace tracker::photos {
static_assert(maxSide==STBI_MAX_DIMENSIONS);

bool decodePhoto(const uint8_t* src,size_t length,Photo& out) {
  int width=0,height=0;
  if (!dimensions(src,length,width,height)) return false;
  int x=0,y=0;
  auto* rgb=stbi_load_from_memory(src,int(length),&x,&y,nullptr,3);
  if (!rgb) return false;
  const bool ok=x==width && y==height;
  if (ok) {
    // Pack RGB888 in place. Each output pixel ends before the next input.
    auto* pixels=reinterpret_cast<uint16_t*>(rgb);
    for (int i=0;i<x*y;++i) {
      const auto* p=rgb+3*i;
      pixels[i]=((p[0]&0xf8)<<8)|((p[1]&0xfc)<<3)|(p[2]>>3);
    }
    fit(pixels,x,y,out);
    out.width=x;
    out.height=y;
  }
  stbi_image_free(rgb);
  return ok;
}
} // namespace tracker::photos
