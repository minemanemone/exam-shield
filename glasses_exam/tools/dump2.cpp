#include <iostream>
#include "../src/display.h"
int main(){
  struct V{const char* n; int block; double speed, tex; Background background;};
  V vs[3]={{"A",3,48,0.55,Background::Static},{"B",4,60,0.60,Background::Static},{"C",4,60,0.60,Background::Opposite}};
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=v.speed; dc.texAmp=v.tex; dc.block=v.block; dc.background=v.background;
    MotionDisplay d("726","591",dc,502);
    for(int i=0;i<90;i++) d.frame((long)(i*4)).scaled(3).saveBMP(std::string("/tmp/v")+v.n+"_"+std::to_string(i)+".bmp");
  }
}
