// SPDX-License-Identifier: MIT
#include "stereo_doubler.h"
#include "dsp_summing.h"
#include <cassert>
#include <cmath>
#include <cstdint>

static bool near(double a,double b,double tolerance)
{
    return std::fabs(a-b)<=tolerance;
}

int main()
{
    const double rates[]={8000.0,44100.0,48000.0,96000.0,192000.0,384000.0};
    for(double sr:rates) {
        stratt::dsp::StereoDoubler doubler;
        doubler.prepare(sr);
        const int frames=static_cast<int>(sr*0.5);
        double inputPower=0.0,sidePower=0.0,leftPower=0.0,rightPower=0.0,cross=0.0,monoPower=0.0;
        std::uint32_t noise=0x6d2b79f5u;
        for(int i=0;i<frames;++i) {
            noise^=noise<<13; noise^=noise>>17; noise^=noise<<5;
            const float mid=(static_cast<float>(noise)/2147483648.0f-1.0f)*0.25f;
            const float side=doubler.process(mid);
            float left=0.0f,right=0.0f;
            stratt::dsp::decodeMidSide(mid,side,left,right);
            const float folded=stratt::dsp::monoFoldDown(left,right);
            assert(std::isfinite(side)&&std::isfinite(left)&&std::isfinite(right));
            assert(near(folded,mid,2.0e-7));
            inputPower+=static_cast<double>(mid)*mid;
            sidePower+=static_cast<double>(side)*side;
            leftPower+=static_cast<double>(left)*left;
            rightPower+=static_cast<double>(right)*right;
            cross+=static_cast<double>(left)*right;
            monoPower+=static_cast<double>(folded)*folded;
        }
        const double inputRms=std::sqrt(inputPower/frames);
        const double sideRms=std::sqrt(sidePower/frames);
        const double rho=cross/std::sqrt(leftPower*rightPower);
        assert(inputRms>0.01);
        assert(sideRms>inputRms*0.08);
        assert(rho<0.99);
        // The mono fold-down is not attenuated: its RMS equals the source Mid.
        assert(near(std::sqrt(monoPower/frames),inputRms,1.0e-7));
    }

    // OFF is a bit-transparent zero-Side decode, including negative samples.
    for(int i=-1000;i<=1000;++i) {
        const float mid=static_cast<float>(i)*0.001f;
        float left=0.0f,right=0.0f;
        stratt::dsp::decodeMidSide(mid,0.0f,left,right);
        assert(left==mid&&right==mid);
        assert(stratt::dsp::monoFoldDown(left,right)==mid);
    }

    // Low-frequency Side remains restrained so the bass stays centred.
    stratt::dsp::StereoDoubler lowBand;
    lowBand.prepare(44100.0);
    double inPower=0.0,sidePower=0.0;
    for(int i=0;i<44100;++i) {
        const float x=0.25f*std::sin(2.0*3.14159265358979323846*40.0*i/44100.0);
        const float side=lowBand.process(x);
        if(i>22050) { inPower+=static_cast<double>(x)*x; sidePower+=static_cast<double>(side)*side; }
    }
    assert(std::sqrt(sidePower/inPower)<0.08);
    return 0;
}
