#include <iostream>
#include "../src/display.h"
int main(){
  struct V{const char* n; int block; double speed, tex, dens;};
  V vs[3]={{"D",4,30,0.25,1.0},{"E",4,30,0.32,0.55},{"F",5,20,0.20,1.0}};
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=v.speed; dc.texAmp=v.tex; dc.block=v.block; dc.density=v.dens;
    MotionDisplay d("726","591",dc,502);
    for(int i=0;i<90;i++) d.frame((long)(i*4)).scaled(3).saveBMP(std::string("/tmp/w")+v.n+"_"+std::to_string(i)+".bmp");
  }
}
