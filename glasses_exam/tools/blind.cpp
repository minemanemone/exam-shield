// 블라인드 테스트용 사진 생성기: 정답은 answers.txt에만 저장
#include <iostream>
#include "../src/experiment.h"
int main(){
  std::mt19937 rng(20261214);
  const char* hex="0123456789";
  struct Item{std::string real,fake; Protection m; double hz; double e;};
  std::vector<Item> items;
  auto rv=[&](){std::string s; for(int i=0;i<3;i++) s+=hex[rng()%10]; return s;};
  for(int i=0;i<4;i++) items.push_back({rv(),rv(),Protection::MotionDecoy,120,1.0/250});
  for(int i=0;i<3;i++) items.push_back({rv(),rv(),Protection::MotionDecoy,60,1.0/120});
  for(int i=0;i<2;i++) items.push_back({rv(),rv(),Protection::Off,120,1.0/250});
  std::shuffle(items.begin(),items.end(),rng);
  std::ofstream ans("/home/claude/blind/answers.txt");
  Image all; int n=items.size();
  for(int i=0;i<n;i++){
    auto&it=items[i]; it.fake==it.real? it.fake="000":it.fake;
    DisplayConfig dc; dc.hz=it.hz; dc.mode=it.m;
    MotionDisplay d(it.real,it.fake,dc,500+i);
    CameraConfig cc; cc.exposure=it.e; CameraModel cam(cc);
    Image ph=cam.capture(d,std::uniform_real_distribution<double>(0,1)(rng),rng);
    ph.scaled(4).saveBMP("/home/claude/blind/p"+std::to_string(i+1)+".bmp");
    ans<<i+1<<","<<it.real<<","<<it.fake<<","<<modeName(it.m)<<","<<it.hz<<"\n";
  }
}
