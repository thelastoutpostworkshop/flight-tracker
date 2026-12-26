#include "Photos.h"
#include "Traffic.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#ifdef ARDUINO_ARCH_ESP32
#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <jpeg_decoder.h>
#endif

namespace tracker {

bool photoEligible(const Aircraft& a) {
  // A leading tilde marks a non-ICAO address. Neither that nor a callsign
  // can identify an aircraft in the thumbnail API.
  return strnlen(a.hex,sizeof a.hex)==6 &&
         strspn(a.hex,"0123456789ABCDEFabcdef")==6 &&
         strnlen(a.registration,sizeof a.registration)<sizeof a.registration &&
         !a.registration[strspn(a.registration,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-")];
}

namespace photos {
bool requestUrl(const Aircraft& a,char (&url)[128]) {
  if (!photoEligible(a)) return false;
  snprintf(url,sizeof url,"https://airport-data.com/api/ac_thumb.json?m=%s&n=1%s%s",
           a.hex,*a.registration?"&r=":"",a.registration);
  return true;
}

static bool digits(const char* s,size_t count) {
  return strspn(s,"0123456789")==count;
}

// Both links must identify the same numerical photo, including the older
// six-digit file names used in the /000/ directory. No arbitrary hosts,
// redirects, query strings or escaped paths are accepted.
static bool linked(const char* url,const char* page) {
  constexpr char pictures[]="https://airport-data.com/images/aircraft/thumbnails/";
  constexpr char pages[]="https://airport-data.com/aircraft/photo/";
  if (strncmp(url,pictures,sizeof pictures-1) || strncmp(page,pages,sizeof pages-1)) return false;
  const char* path=url+sizeof pictures-1;
  const char* id=page+sizeof pages-1;
  if (!digits(id,9) || (id[9] && strcmp(id+9,".html"))) return false;
  if (strncmp(path,id,3) || path[3]!='/' || strncmp(path+4,id+3,3) || path[7]!='/') return false;
  const char* file=path+8;
  size_t len=strspn(file,"0123456789");
  if (len<1 || len>9 || strcmp(file+len,".jpg") || strspn(id,"0")<9-len) return false;
  return !strncmp(file,id+9-len,len);
}

bool metadata(const char* body,size_t length,Photo& out,char (&image)[128]) {
  if (!body || !length || length>2048) return false;
  JsonDocument doc;
  if (deserializeJson(doc,body,length,DeserializationOption::NestingLimit(4)) ||
      doc["status"]!=200 || doc["count"]!=1 || !doc["data"].is<JsonArray>()) return false;
  auto row=doc["data"][0].as<JsonObjectConst>();
  auto url=row["image"].as<JsonString>(), page=row["link"].as<JsonString>();
  auto by=row["photographer"].as<JsonString>();
  if (!url.size() || url.size()>=sizeof image || url.size()!=strlen(url.c_str()) ||
      !page.size() || page.size()>=sizeof out.link || page.size()!=strlen(page.c_str()) ||
      !by.size() || by.size()>=sizeof out.credit || !linked(url.c_str(),page.c_str())) return false;
  for (size_t i=0;i<by.size();++i) if (uint8_t(by.c_str()[i])<32) return false;
  strcpy(out.credit,by.c_str());
  strcpy(out.link,page.c_str());
  strcpy(image,url.c_str());
  return true;
}

bool dimensions(const uint8_t* jpeg,size_t length,int& width,int& height) {
  if (!jpeg || length<12 || length>sizeof(Photo::jpeg) ||
      jpeg[0]!=255 || jpeg[1]!=0xd8 || jpeg[length-2]!=255 || jpeg[length-1]!=0xd9) return false;
  // Check the baseline frame before allocating any decoder output. Limit
  // the number of pixels even for a very small compressed input.
  bool frame=false;
  for (size_t pos=2;pos+4<=length-2;) {
    if (jpeg[pos++]!=255) return false;
    uint8_t marker=jpeg[pos++];
    const auto* p=jpeg+pos;
    size_t n=p[0]*256+p[1];
    if (n<2 || n>length-2-pos) return false;
    if (marker==0xda) return frame && n>=8 && pos+n<length-2;
    if (marker==0xc0) {
      if (frame || n<11 || p[2]!=8 || (p[7]!=1 && p[7]!=3) || n!=size_t(8+3*p[7])) return false;
      height=p[3]*256+p[4];
      width=p[5]*256+p[6];
      if (width<16 || height<16 || width>480 || height>480) return false;
      frame=true;
    } else if (marker!=0xc4 && marker!=0xdb && marker!=0xdd &&
               marker!=0xfe && (marker<0xe0 || marker>0xef)) return false;
    pos+=n;
  }
  return false;
}

static uint16_t blend(uint16_t a,uint16_t b,int t) {
  int r=((a>>11)*(256-t)+(b>>11)*t+128)>>8;
  int g=(((a>>5)&63)*(256-t)+((b>>5)&63)*t+128)>>8;
  int blue=((a&31)*(256-t)+(b&31)*t+128)>>8;
  return (r<<11)|(g<<5)|blue;
}

// Scale both views from the decoded JPEG on the worker, once per lookup.
// Sample pixel centers with clamped edges. Keep any letterboxing outside
// the image so portrait and landscape aircraft never get stretched.
static void scale(const uint16_t* rgb,int width,int height,uint16_t* dest,int cols,int rows) {
  std::fill_n(dest,cols*rows,uint16_t(0));
  if (!rgb || width<=0 || height<=0 || width>480 || height>480) return;
  int w=std::max(1,std::min(cols,rows*width/height));
  int h=std::max(1,std::min(rows,cols*height/width));
  auto coord=[](int i,int src,int dst) {
    return std::clamp((2*i+1)*src*128/dst-128,0,(src-1)*256);
  };
  for (int y=0;y<h;++y) {
    int sy=coord(y,height,h);
    const auto* top=rgb+(sy>>8)*width;
    const auto* bottom=rgb+std::min((sy>>8)+1,height-1)*width;
    auto* dst=dest+(y+(rows-h)/2)*cols+(cols-w)/2;
    for (int x=0;x<w;++x) {
      int sx=coord(x,width,w),left=sx>>8,right=std::min(left+1,width-1);
      dst[x]=blend(blend(top[left],top[right],sx&255),
                   blend(bottom[left],bottom[right],sx&255),sy&255);
    }
  }
}

void fit(const uint16_t* rgb,int width,int height,Photo& out) {
  scale(rgb,width,height,out.pixels,tileWidth,tileHeight);
  scale(rgb,width,height,out.full,480,272);
}

#ifdef ARDUINO_ARCH_ESP32
static bool decode(uint8_t* src,size_t n,uint16_t* rgb,int width,int height) {
  esp_jpeg_image_cfg_t cfg{};
  cfg.indata=src;
  cfg.indata_size=n;
  cfg.outbuf=reinterpret_cast<uint8_t*>(rgb);
  cfg.outbuf_size=size_t(width)*height*sizeof(uint16_t);
  cfg.out_format=JPEG_IMAGE_FORMAT_RGB565;
  esp_jpeg_image_output_t info{};
  return esp_jpeg_decode(&cfg,&info)==ESP_OK && info.width==width &&
         info.height==height && info.output_len==cfg.outbuf_size;
}

bool selfTest() {
  // 16 x 16 solid RGB(224,40,56), baseline JPEG, quality 85, 4:2:0.
  uint8_t jpeg[]={
    255,216,255,224,0,16,74,70,73,70,0,1,1,0,0,1,0,1,0,0,255,219,0,67,
    0,5,3,4,4,4,3,5,4,4,4,5,5,5,6,7,12,8,7,7,7,7,15,11,
    11,9,12,17,15,18,18,17,15,17,17,19,22,28,23,19,20,26,21,17,17,24,33,24,
    26,29,29,31,31,31,19,23,34,36,34,30,36,28,30,31,30,255,219,0,67,1,5,5,
    5,7,6,7,14,8,8,14,30,20,17,20,30,30,30,30,30,30,30,30,30,30,30,30,
    30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,30,
    30,30,30,30,30,30,30,30,30,30,30,30,30,30,255,192,0,17,8,0,16,0,16,3,
    1,34,0,2,17,1,3,17,1,255,196,0,21,0,1,1,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,6,255,196,0,20,16,1,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,255,196,0,21,1,1,1,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,6,8,255,196,0,20,17,1,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,255,218,0,12,3,1,0,2,17,3,17,0,63,0,141,0,105,73,63,255,217,
  };
  int w=0,h=0;
  uint16_t rgb[16*16]{};
  if (!dimensions(jpeg,sizeof jpeg,w,h) || w!=16 || h!=16 ||
      !decode(jpeg,sizeof jpeg,rgb,w,h)) return false;
  // Allow integer IDCT rounding while checking the native RGB565 byte order.
  for (auto pixel:rgb) {
    int r=pixel>>11,g=(pixel>>5)&63,b=pixel&31;
    if (r<26 || r>30 || g<7 || g>13 || b<5 || b>9) return false;
  }
  return true;
}

// A small optional job shares the existing single network worker. The
// deadline covers metadata and the JPEG together. Each read also has a
// finite timeout so a slow source cannot monopolize the feed worker.
static size_t download(const char* url,uint8_t* dest,size_t capacity,uint32_t start) {
  constexpr uint32_t budget=7500;
  uint32_t elapsed=millis()-start;
  if (elapsed>=budget) return 0;
  esp_http_client_config_t cfg{};
  cfg.url=url;
  cfg.crt_bundle_attach=esp_crt_bundle_attach;
  cfg.user_agent="FlightTracker/1.3 (ESP32-S3)";
  cfg.timeout_ms=std::min<uint32_t>(3000,budget-elapsed);
  cfg.disable_auto_redirect=true;
  cfg.buffer_size=2048;
  auto client=esp_http_client_init(&cfg);
  if (!client) return 0;
  esp_http_client_set_header(client,"Accept-Encoding","identity");
  size_t used=0;
  if (esp_http_client_open(client,0)==ESP_OK) {
    int64_t n=esp_http_client_fetch_headers(client);
    if (n>=0 && n<=int64_t(capacity) && esp_http_client_get_status_code(client)==200) {
      while (used<capacity && millis()-start<budget) {
        int got=esp_http_client_read(client,reinterpret_cast<char*>(dest+used),
                                     std::min<size_t>(2048,capacity-used));
        if (got<=0) break;
        used+=got;
        if (esp_http_client_is_complete_data_received(client)) break;
      }
      if ((n>0 && size_t(n)!=used) || !esp_http_client_is_complete_data_received(client)) used=0;
    }
    esp_http_client_close(client);
  }
  esp_http_client_cleanup(client);
  return used;
}
#endif
} // namespace photos

bool fetchPhoto(const Aircraft& a,Photo& out) {
  out.size=0;
  out.hex[0]=out.credit[0]=out.link[0]=0;
#ifdef ARDUINO_ARCH_ESP32
  char url[128];
  if (!photos::requestUrl(a,url)) return false;
  const uint32_t start=millis();
  size_t n=photos::download(url,out.jpeg,2048,start);
  if (!photos::metadata(reinterpret_cast<const char*>(out.jpeg),n,out,url)) return false;
  n=photos::download(url,out.jpeg,sizeof out.jpeg,start);
  int width=0,height=0;
  if (!photos::dimensions(out.jpeg,n,width,height)) return false;
  size_t bytes=size_t(width)*height*sizeof(uint16_t);
  auto* rgb=static_cast<uint16_t*>(heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if (!rgb) return false;
  bool ok=photos::decode(out.jpeg,n,rgb,width,height);
  if (ok) {
    photos::fit(rgb,width,height,out);
    strcpy(out.hex,a.hex);
    out.size=n;
  }
  heap_caps_free(rgb);
  return ok;
#else
  (void)a;
  return false;
#endif
}
} // namespace tracker
