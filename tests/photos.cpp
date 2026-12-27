#include "../Photos.h"
#include "../Traffic.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

void testPhotos() {
  using namespace tracker;
  Aircraft a;
  char url[128]{};
  Photo photo;
  assert(photos::selfTest(photo));
  assert(!photos::requestUrl(a,url));
  assert(!photos::largeRequest(a,url));
  strcpy(a.hex,"~A0B1C2");
  assert(!photos::requestUrl(a,url));
  strcpy(a.hex,"A0B1C2");
  assert(photos::largeRequest(a,url) && !strcmp(url,"https://api.planespotters.net/pub/photos/hex/A0B1C2"));
  assert(photos::requestUrl(a,url) && !strcmp(url,"https://airport-data.com/api/ac_thumb.json?m=A0B1C2&n=1"));
  strcpy(a.registration,"C-TEST");
  assert(photos::requestUrl(a,url) && strstr(url,"&r=C-TEST"));
  strcpy(a.registration,"C-TEST&x=x");
  assert(!photos::requestUrl(a,url));
  assert(!photos::largeRequest(a,url));

  std::string cdn="https://t.plnspttrs.net/12345/1234567_a1b2c3d4ef_280.jpg";
  std::string detail="https://www.planespotters.net/photo/1234567/test-aircraft?utm_source=api";
  auto large=[&](const std::string& src,const std::string& page,const std::string& author) {
    std::string json=R"({"photos":[{"id":"1234567","thumbnail_large":{"src":")"+src+
      R"("},"link":")"+page+R"(","photographer":")"+author+R"("}]})";
    return photos::largeMetadata(json.data(),json.size(),photo);
  };
  assert(large(cdn,detail,"Photographer"));
  assert(cdn==photo.source && detail==photo.link && !strcmp(photo.credit,"Photographer"));
  assert(!large(cdn+"?a=b",detail,"Test"));
  assert(!large("https://t.plnspttrs.net.example/12345/1234567_a1b2c3d4ef_280.jpg",detail,"Test"));
  assert(!large("https://t.plnspttrs.net/12345/1234500_a1b2c3d4ef_280.jpg",detail,"Test"));
  assert(!large(cdn,"https://www.planespotters.net/photo/1234568/test-aircraft?utm_source=api","Test"));
  assert(!large(cdn,"https://www.planespotters.net/photo/1234567/../test?utm_source=api","Test"));
  assert(!large(cdn,detail,"") && !large(cdn,detail,"a\\u0000b"));
  assert(!photos::largeMetadata("{}",2,photo));
  photo.size=photos::maxBytes;
  assert(photo.validSize());
  ++photo.size;
  assert(!photo.validSize());

  std::string origin="https://airport-data.com/";
  std::string image=origin+"images/aircraft/thumbnails/000/123/123456.jpg";
  std::string link=origin+"aircraft/photo/000123456";
  auto parse=[&](const std::string& pic,const std::string& page,const std::string& author) {
    std::string payload=R"({"status":200,"count":1,"data":[{"image":")"+pic+
      R"(","link":")"+page+R"(","photographer":")"+author+R"("}]})";
    return photos::metadata(payload.data(),payload.size(),photo,url);
  };
  assert(parse(image,link,"Test only"));
  assert(!photo.source[0]);
  assert(image==url && link==photo.link && !strcmp(photo.credit,"Test only"));
  assert(parse(origin+"images/aircraft/thumbnails/001/234/001234567.jpg",
               origin+"aircraft/photo/001234567","Test"));
  assert(!parse("https://airport-data.com.example/pic.jpg",link,"Test"));
  assert(!parse(image+"?x=y",link,"Test"));
  assert(!parse(origin+"images/aircraft/thumbnails/../123/123456.jpg",link,"Test"));
  assert(!parse(image,link+"2","Test"));
  assert(!parse(image,origin+"aircraft/photo/000123457","Test"));
  assert(!parse(image,"javascript:alert()","Test"));
  assert(!parse(image,link,""));
  assert(!parse(image,link,std::string(81,'A')));
  assert(!parse(image,link,"abc\\u0000def"));
  assert(!photos::metadata("{}",2,photo,url));

  // Minimal marker structure for dimension checks only, no third-party image.
  uint8_t header[]={255,216,255,224,0,2,255,192,0,11,8,0,133,0,199,1,1,17,0,
                    255,218,0,8,1,1,0,0,63,0,0,255,217};
  int w=0,h=0;
  assert(photos::dimensions(header,sizeof header,w,h) && w==199 && h==133);
  for (size_t n=0;n<sizeof header;++n) assert(!photos::dimensions(header,n,w,h));
  header[7]=194;
  assert(photos::dimensions(header,sizeof header,w,h));
  assert(!photos::decodePhoto(header,sizeof header,photo));
  header[11]=1; header[12]=24; header[13]=1; header[14]=242;
  assert(photos::dimensions(header,sizeof header,w,h) && w==498 && h==280);
  header[11]=2;
  assert(!photos::dimensions(header,sizeof header,w,h)); // area limit
  header[11]=0;
  header[7]=193;
  assert(!photos::dimensions(header,sizeof header,w,h));
  header[7]=192;
  header[13]=2;
  assert(!photos::dimensions(header,sizeof header,w,h));
  header[5]=255;
  assert(!photos::dimensions(header,sizeof header,w,h));

  uint16_t pixels[]={0xf800,0x07e0,0x001f,0xffff};
  photos::fit(pixels,2,2,photo);
  assert(!photo.pixels[0] && !photo.pixels[127]);
  assert(photo.pixels[28]==0xf800 && photo.pixels[99]==0x07e0);
  assert(photo.pixels[71*128+28]==0x001f && photo.pixels[71*128+99]==0xffff);
  assert(photo.full[103]==0 && photo.full[104]==0xf800 && photo.full[375]==0x07e0);
  assert(photo.full[271*480+104]==0x001f && photo.full[271*480+375]==0xffff);
  assert(photo.full[136*480+240]!=0xffff); // blended center
  photos::fit(pixels,4,1,photo);
  assert(photo.full[75*480]==0 && photo.full[76*480]==0xf800 && photo.full[195*480+479]==0xffff);
  photos::fit(pixels,1,4,photo);
  assert(photo.full[205]==0 && photo.full[206]==0xf800 && photo.full[271*480+273]==0xffff);
  photos::fit(nullptr,2,2,photo);
  assert(!photo.full[136*480+240] && !photo.pixels[36*128+64]);
  photo.size=12;
  strcpy(photo.hex,"A0B1C2");
  assert(!fetchPhoto(a,photo) && !photo.size && !photo.hex[0]);
  std::puts("PASS: both photo providers, credits, bounded baseline and progressive JPEG, RGB565 fitting");
}
