#include <iostream>
#include "../src/experiment.h"
int main(){
  struct V{const char* n; double speed,tex; int block;};
  V vs[3]={{"M",30,0.30,2},{"N",24,0.24,2},{"O",18,0.20,3}};
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=v.speed; dc.texAmp=v.tex; dc.block=v.block; dc.soft=true;
    const int S=16;
    MotionDisplay d("726","591",dc,502,S);
    for(int i=0;i<90;i++) d.frame((long)(i*4)).scaled(2).saveBMP(std::string("/tmp/z")+v.n+"_"+std::to_string(i)+".bmp");
    int real=0,N=100; std::mt19937 rng(5); CameraConfig cc; cc.exposure=1.0/250; CameraModel cam(cc); Reader rd(S);
    for(int t=0;t<N;t++){ MotionDisplay dd("726","591",dc,1000+t,S);
      Image ph=cam.capture(dd,std::uniform_real_distribution<double>(0,1)(rng),rng);
      if(rd.read(ph,{"726","591","058","413"},true).value=="726") ++real; }
    std::cout<<v.n<<": 사진 한 장으로 실제 값 읽음 "<<real<<"/"<<N<<" (우연 25)\n";
  }
}
