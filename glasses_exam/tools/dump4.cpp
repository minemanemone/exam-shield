#include <iostream>
#include "../src/display.h"
int main(){
  struct V{const char* n; int block; double speed, tex;};
  V vs[3]={{"G",2,40,0.30},{"H",2,40,0.40},{"I",3,50,0.40}};
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=v.speed; dc.texAmp=v.tex; dc.block=v.block;
    MotionDisplay d("726","591",dc,502);
    for(int i=0;i<90;i++) d.frame((long)(i*4)).scaled(2).saveBMP(std::string("/tmp/x")+v.n+"_"+std::to_string(i)+".bmp");
  }
}
