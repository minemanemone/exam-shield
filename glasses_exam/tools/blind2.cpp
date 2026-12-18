#include <iostream>
#include "../src/experiment.h"
int main(){
  std::mt19937 rng(777);
  auto rv=[&](){std::string s; for(int i=0;i<3;i++) s+=char('0'+rng()%10); return s;};
  struct It{std::string r,f; double hz,e;}; std::vector<It> its;
  for(int i=0;i<4;i++) its.push_back({rv(),rv(),120,1.0/250});
  for(int i=0;i<4;i++) its.push_back({rv(),rv(),120,1.0/120});
  std::ofstream ans("/home/claude/blind/answers2.txt");
  for(size_t i=0;i<its.size();i++){
    auto&t=its[i]; if(t.f==t.r) t.f="999";
    DisplayConfig dc; dc.hz=t.hz; dc.mode=Protection::DecoyDominant; dc.decoyAmp=0.5; dc.realAmp=0.22;
    MotionDisplay d(t.r,t.f,dc,300+i); CameraConfig cc; cc.exposure=t.e; CameraModel cam(cc);
    Image ph=cam.capture(d,std::uniform_real_distribution<double>(0,1)(rng),rng);
    ph.scaled(4).saveBMP("/home/claude/blind/q"+std::to_string(i+1)+".bmp");
    // 사람이 보는 장면: 100ms(12 새로고침) 평균
    if(i==0){Image avg(d.width(),d.height()); for(int k=0;k<12;k++){Image f=d.frame(k); f*=1.f/12; avg+=f;} avg.scaled(4).saveBMP("/home/claude/blind/human_view.bmp");}
    ans<<i+1<<","<<t.r<<","<<t.f<<","<<t.e<<"\n";
  }
}
