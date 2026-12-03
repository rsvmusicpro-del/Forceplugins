#include "dsp_summing.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <initializer_list>
int main() {
 using namespace stratt::dsp;
 for(float dry:{-16.0f,-1.0f,-0.25f,0.0f,0.25f,1.0f,16.0f}) {
  assert(linearBlend(dry,3.0f,0.0f)==dry);
  assert(linearBlend(dry,3.0f,1.0f)==3.0f);
  assert(linearBlend(dry,dry,0.37f)==dry);
 }
 const float a=1.0e8f,b=-1.0e8f,g=1.0f,h=1.00000011920928955078125f;
 const float precise=sumProducts(a,g,b,h);
 assert(precise<0.0f&&std::isfinite(precise));
 for(int i=-1000;i<=1000;++i) {
  const float x=static_cast<float>(i)*0.03125f,y=static_cast<float>(1000-i)*0.0078125f;
  const float gx=0.1f+static_cast<float>((i+1000)%37)*0.025f,gy=0.2f+static_cast<float>((i+1000)%29)*0.03125f;
  assert(sumProducts(x,gx,y,gy)==static_cast<float>(static_cast<double>(x)*gx+static_cast<double>(y)*gy));
 }
 for(float mid:{-4.0f,-1.0f,-0.125f,0.0f,0.125f,1.0f,4.0f}) for(float side:{-3.0f,-0.5f,0.0f,0.5f,3.0f}) {
  float left=0.0f,right=0.0f;decodeMidSide(mid,side,left,right);
  assert(std::fabs(monoFoldDown(left,right)-mid)<=2.0e-7f*std::fmax(1.0f,std::fabs(mid)));
 }
 assert(std::isfinite(linearBlend(std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),0.5f)));
 assert(linearBlend(0.25f,0.75f,-2.0f)==0.25f);
 assert(linearBlend(0.25f,0.75f,2.0f)==0.75f);
 assert(linearBlend(0.25f,0.75f,std::numeric_limits<float>::quiet_NaN())==0.25f);
 assert(linearBlend(std::numeric_limits<float>::quiet_NaN(),0.75f,0.0f)==0.0f);
 assert(std::isfinite(sumProducts(std::numeric_limits<float>::max(),2.0f,0.0f,0.0f)));
 assert(std::isfinite(sumProducts(std::numeric_limits<float>::infinity(),1.0f,0.0f,0.0f)));
 float left=0.0f,right=0.0f;
 decodeMidSide(std::numeric_limits<float>::max(),std::numeric_limits<float>::max(),left,right);
 assert(std::isfinite(left)&&std::isfinite(right)&&right==0.0f);
 assert(monoFoldDown(std::numeric_limits<float>::max(),std::numeric_limits<float>::max())==std::numeric_limits<float>::max());
 assert(monoFoldDown(std::numeric_limits<float>::quiet_NaN(),0.5f)==0.25f);
 assert(finiteAudioOutput(0.75f)==0.75f);
 assert(finiteAudioOutput(-0.75f)==-0.75f);
 assert(finiteAudioOutput(std::numeric_limits<float>::quiet_NaN())==0.0f);
 assert(finiteAudioOutput(std::numeric_limits<float>::infinity())==0.0f);
 assert(finiteAudioOutput(-std::numeric_limits<float>::infinity())==0.0f);
 return 0;
}
