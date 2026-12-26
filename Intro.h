// Airport at dawn. Shared with the desktop renderer via Screen.cpp.
namespace dawn {
struct Point { int x,y; };

// Convex silhouettes in local pixel coordinates. Clip the spans in box().
template<size_t N>
void shape(int x,int y,Color color,const Point (&points)[N]) {
  int top=points[0].y, bottom=top;
  for (auto p:points) { top=std::min(top,p.y); bottom=std::max(bottom,p.y); }
  for (int j=top;j<bottom;++j) {
    int left=1000,right=-1000;
    auto a=points[N-1];
    for (auto b:points) {
      if ((a.y<=j)!=(b.y<=j)) {
        int u=a.x+(b.x-a.x)*(2*(j-a.y)+1)/(2*(b.y-a.y));
        left=std::min(left,u);
        right=std::max(right,u);
      }
      a=b;
    }
    if (left<=right) box(x+left,y+j,right-left+1,1,color);
  }
}

void jet(int x,int y,int ms) {
  constexpr Color navy=rgb(0x08192f), shade=rgb(0x597198), white=rgb(0xfff3dd);
  constexpr Color fin=rgb(0x0c5066), stripe=rgb(0x3bebdd);
  // Far wing, fin and stabilizer behind the lit side of the airframe.
  shape(x,y,shade,{{-18,1},{-44,-21},{-37,-22},{11,-5}});
  shape(x,y,fin,{{-73,11},{-86,-20},{-77,-22},{-46,8}});
  shape(x,y,stripe,{{-80,-7},{-70,-15},{-66,-11},{-77,0}});
  shape(x,y,navy,{{-84,13},{-95,4},{-89,3},{-62,11}});
  shape(x,y,navy,{{-86,12},{54,-20},{68,-21},{79,-18},{87,-12},{81,-8},
                  {64,-3},{-40,18},{-62,18},{-83,15}});
  shape(x,y,white,{{-85,12},{56,-21},{66,-22},{76,-19},{86,-13},{79,-11},
                   {-48,15},{-69,16}});
  shape(x,y,shade,{{-70,15},{85,-13},{80,-9},{-41,17}});
  shape(x,y,navy,{{61,-17},{76,-19},{80,-15},{62,-13}});
  stroke(x+70,y-20,x+73,y-14,white);
  for (int i=-46;i<=54;i+=5) if (i!=-26 && i!=34)
    box(x+i,y-5-(i*21)/100,2,3,navy);
  shape(x,y,fin,{{-87,12},{-69,7},{-56,17},{-72,17}});
  shape(x,y,navy,{{-62,12},{-95,23},{-85,23},{-51,14}});
  shape(x,y,navy,{{-12,3},{19,-3},{-46,38},{-58,39}});
  shape(x,y,shade,{{-12,2},{17,-3},{-51,36},{-58,37}});
  stroke(x-57,y+36,x-9,y+1,white);
  shape(x,y,navy,{{9,6},{30,0},{35,4},{35,12},{31,15},{11,16},{6,13}});
  shape(x,y,fin,{{8,7},{31,1},{33,7},{8,12}});
  stroke(x+8,y+7,x+31,y+1,stripe);
  stroke(x+31,y+1,x+34,y+13,white);
  if (ms%820<100) {
    box(x-60,y+36,6,1,white);
    box(x-58,y+34,1,5,white);
  } else box(x-59,y+36,3,2,rgb(0xff4040));
}

Color mix(int a,int b,int pct) {
  auto part=[&](int shift) {
    return (((a>>shift)&255)*(100-pct)+((b>>shift)&255)*pct)/100;
  };
  return rgb((part(16)<<16)|(part(8)<<8)|part(0));
}

void landscape(int ms) {
  constexpr Color night=rgb(0x071628), lights=rgb(0xffc684), aquaLight=rgb(0x70f4e5);
  // A banded sky and a rising disk behind the mountains.
  for (int y=0;y<203;++y) {
    Color sky=y<100 ? mix(0x061531,0x235475,y) :
              y<158 ? mix(0x235475,0xfa9479,(y-100)*100/58) :
                      mix(0xfa9479,0xffd68e,(y-158)*100/45);
    box(0,y,width,1,sky);
  }
  for (int i=1;i<54;++i)
    pixel((241*i+13*i*i)%480,(67*i+3*i*i)%101,rgb(0xdaedff),3+i%6);
  const int sun=167-ms/130;
  for (int j=-47;j<=47;++j) {
    int half=int(sqrtf(float(47*47-j*j)));
    box(353-half,sun+j,half*2+1,1,mix(0xfffee3,0xffb14e,j+48));
  }
  // High wisps catch light from below and drift slowly across the disk.
  for (int i=0;i<8;++i) {
    int x=(i*181+25)%510-66-ms/(100+12*i), y=111+(37*i)%57;
    shape(x,y,rgb(0xe99087),{{-15,0},{21,-3},{65,-2},{108,1}});
    box(x+18,y+1,61,1,lights);
  }
  for (int x=0;x<width;++x) {
    int y=174+int(10*sinf(x*.038f)+7*sinf(x*.012f)+3*cosf(x*.12f));
    box(x,y,1,203-y,rgb(0x895979));
    int near=185+int(5*sinf(x*.07f)+7*cosf(x*.019f));
    box(x,near,1,203-near,rgb(0x503e62));
  }
  for (int i=0;i<49;i++) {
    int x=10*i,h=6+((i*97+i*i*11)%26);
    box(x,203-h,10,h,rgb(0x263251));
    for (int y=205-h;y<200;y+=4)
      if ((y+i)%7<3) box(x+2,y,4,1,lights);
  }
  // Control tower, radar pulses, terminal windows and edge lights.
  int pulse=ms<300 ? 1300 : ms-(ms<1600 ? 300 : 1600);
  if (ms>=300 && pulse<900)
    for (int k=0;k<2;++k) {
      int r=4+pulse/20-k*9;
      if (r>1) ring(65,116,float(r),mix(0xffc393,0x9b7d8d,pulse/9));
    }
  box(60,151,11,52,night);
  box(69,151,2,44,rgb(0x70455c));
  shape(65,138,night,{{-21,-2},{21,-2},{12,16},{-12,16}});
  shape(65,139,rgb(0x75c8cf),{{-17,0},{17,0},{12,8},{-13,8}});
  for (int i=-2;i<=2;++i) stroke(65+i*6,139,65+i*5,147,night);
  box(51,132,29,4,night);
  box(64,116,2,17,night);
  box(74,124,1,11,night);
  box(63,115,4,3,pulse<350?rgb(0xfff6b8):rgb(0xff4937));
  box(0,193,width,13,night);
  for (int i=0;i<48;i++) box(i*10,196,7,2,i%3?lights:aquaLight);
  box(0,204,width,68,night);
  box(0,208,width,13,rgb(0x22324a));
  box(0,209,width,1,rgb(0xa67971));
  for (int i=0;i<18;++i) {
    int x=i*29-(ms/15)%29;
    box(x,209,4,2,lights);
    box(x-3,216,9,1,rgb(0x98b5bc));
    box(x,222,3,2,aquaLight);
  }
}
} // namespace dawn

void introPage(const View& v) {
  const int ms=int(std::min(v.now-v.introStart,View::introMs));
  dawn::landscape(ms);
  // A shallow climb with a slight ease at the top, timed to the fly-by.
  const float t=ms/3000.f, path=t*(1.4f-.4f*t);
  int x=-105+int(487*path), y=181-int(119*path*path);
  dawn::jet(x,y,ms);
  constexpr Color sky=rgb(0x70f4e5), white=rgb(0xfff6e9);
  int rise=std::max(0,14-ms/32);
  box(22,25+rise,21,2,sky);
  text(51,30+rise,caption,"THE LAST OUTPOST WORKSHOP",sky);
  int next=text(20,69+rise,hero,"Flight",white);
  text(next+9,69+rise,hero,"Tracker",sky);
  char build[20];
  snprintf(build,sizeof build,"v%s",tracker::version);
  text(20,252,caption,build,rgb(0xb6cbdd));
  const char* skip=tr("Tap to skip","Toucher pour passer");
  text(458-sizeOf(caption,skip),252,caption,skip,white);
  box(0,269,width*ms/View::introMs,3,sky);
}
