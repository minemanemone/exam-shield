// 경계 자국 공격: 사진에서 무늬가 끊기는 곳(기울기)을 찾아 글자 윤곽과 맞춰 보는 판독기
#include <iostream>
#include "../src/experiment.h"
static Image gradMag(const Image& im){
  int W=im.width(),H=im.height(); Image g(W,H);
  for(int y=1;y<H-1;y++) for(int x=1;x<W-1;x++){
    float dx=im.at(x+1,y)-im.at(x-1,y), dy=im.at(x,y+1)-im.at(x,y-1);
    g.at(x,y)=std::sqrt(dx*dx+dy*dy);
  }
  return g;
}
static std::vector<float> band(const std::string& txt,int S,int r){
  Mask m=GlyphFont::makeMask(txt,S,MotionDisplay::kMaxChars); int W=m.w,H=m.h;
  std::vector<float> b((size_t)W*H,0.f);
  for(int y=0;y<H;y++) for(int x=0;x<W;x++){
    bool any=false,all=true;
    for(int dy=-r;dy<=r;dy++) for(int dx=-r;dx<=r;dx++){
      int xx=x+dx,yy=y+dy; bool v=(xx>=0&&yy>=0&&xx<W&&yy<H)?m.at(xx,yy):0;
      any|=v; all&=v; }
    b[(size_t)y*W+x]=(any&&!all)?1.f:0.f;
  }
  return b;
}
static std::string readEdge(const Image& ph,const std::vector<std::string>& c,int S){
  Image g=gradMag(ph); double mg=g.mean(); std::string best; double bs=-1e9;
  for(auto&t:c){ auto b=band(t,S,2); double mb=0; for(float v:b) mb+=v; mb/=b.size();
    double sxy=0,sxx=0,syy=0; for(size_t i=0;i<b.size();i++){double x=g[i]-mg,y=b[i]-mb; sxy+=x*y;sxx+=x*x;syy+=y*y;}
    double sc=sxy/(std::sqrt(sxx*syy)+1e-9); if(sc>bs){bs=sc;best=t;} }
  return best;
}
int main(){
  struct V{const char* n; int block; Background background;};
  V vs[]={{"거친 점 1px, 배경 정지",1,Background::Static},{"거친 점 2px, 배경 정지",2,Background::Static},{"거친 점 3px, 배경 정지",3,Background::Static},{"거친 점 4px, 배경 정지",4,Background::Static},{"거친 점 2px, 배경 반대로 움직임",2,Background::Opposite}};
  const int S=20; const int N=100;
  std::cout<<"경계 자국 판독기가 사진 한 장으로 실제 값을 맞힌 비율 (후보 4개, 우연 25%)\\n";
  for(auto&v:vs){
    DisplayConfig dc; dc.hz=120; dc.mode=Protection::MotionOnly; dc.speed=28; dc.texAmp=0.35; dc.block=v.block; dc.soft=false; dc.background=v.background;
    std::mt19937 rng(11); CameraConfig cc; cc.exposure=1.0/250; CameraModel cam(cc); int ok=0;
    for(int t=0;t<N;t++){
      MotionDisplay d("726","591",dc,2000+t,S);
      Image ph=cam.capture(d,std::uniform_real_distribution<double>(0,1)(rng),rng);
      if(readEdge(ph,{"726","591","058","413"},S)=="726") ++ok; }
    std::cout<<"  "<<v.n<<" : "<<ok<<"%\\n";
  }
}
