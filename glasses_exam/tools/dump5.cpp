#include <iostream>
#include "../src/experiment.h"
int main(){
  struct V{const char* n; int scale,block; double speed,tex; Background background;};
  V vs[3]={{"J",16,2,45,0.45,Background::Static},{"K",16,2,45,0.45,Background::Opposite},{"L",20,3,60,0.50,Background::Opposite}};
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=v.speed; dc.texAmp=v.tex; dc.block=v.block; dc.background=v.background;
    MotionDisplay d("726","591",dc,502,v.scale);
    for(int i=0;i<90;i++) d.frame((long)(i*4)).scaled(2).saveBMP(std::string("/tmp/y")+v.n+"_"+std::to_string(i)+".bmp");
    // 보안 확인: 사진 한 장으로 AI(판독기)가 실제 값을 읽는 비율
    int real=0,N=100; std::mt19937 rng(5); CameraConfig cc; cc.exposure=1.0/250; CameraModel cam(cc); Reader rd(v.scale);
    for(int t=0;t<N;t++){ MotionDisplay dd("726","591",dc,1000+t,v.scale);
      Image ph=cam.capture(dd,std::uniform_real_distribution<double>(0,1)(rng),rng);
      if(rd.read(ph,{"726","591","058","413"},true).value=="726") ++real; }
    std::cout<<v.n<<": 사진 한 장으로 실제 값 읽음 "<<real<<"/"<<N<<" (우연 25)\n";
  }
}
