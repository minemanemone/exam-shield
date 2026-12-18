#include <iostream>
#include "../src/display.h"
int main(){
  DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=48; dc.texAmp=0.55;
  MotionDisplay d("726","591",dc,502);
  const int fps=30, N=fps*4;
  for(int i=0;i<N;i++){
    long k=(long)(i*dc.hz/fps);
    d.frame(k).scaled(4).saveBMP("/tmp/fr_"+std::to_string(i)+".bmp");
  }
}
