#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include "circuit_adaa.h"
static double ref(double x,double d){d=std::max(0.0,std::min(1.0,d));const double k=0.22*d*(1+5*d);const double base=x/(1+k*std::fabs(x));return base+0.055*d*base*base;}
static double simpson(double lo,double hi,double d){
    const int n=4000;const double h=(hi-lo)/n;double s=ref(lo,d)+ref(hi,d);
    for(int i=1;i<n;++i)s+=(i&1?4.0:2.0)*ref(lo+i*h,d);
    return s*h/(3*(hi-lo));
}
static double simpsonVariable(double x0,double x1,double d0,double d1){
    const int n=20000;const double h=1.0/n;double sum=ref(x0,d0)+ref(x1,d1);
    for(int i=1;i<n;++i){const double t=i*h;sum+=(i&1?4.0:2.0)*ref(x0+(x1-x0)*t,d0+(d1-d0)*t);}
    return sum*h/3.0;
}

static double profileRef(double x,double d,int model){
    static const double curvature[6]={1.0,1.15,0.82,1.65,3.8,5.4};
    static const double asymmetry[6]={1.0,2.0,0.65,0.35,0.08,2.8};
    static const double cleanBlend[6]={0.0,0.0,0.48,0.12,0.0,0.0};
    const double k=0.22*d*(1.0+5.0*d)*curvature[model];
    const double base=x/(1.0+k*std::fabs(x));
    const double level=1.0+(model==0?0.0:(model==1?0.0851:(model==2?0.1076:(model==3?0.1695:(model==4?0.3532:0.5177)))))*d
        +(model==0?0.0:(model==1?0.1938:(model==2?-0.0070:(model==3?0.1498:(model==4?0.3971:0.4591)))))*d*d;
    return level*(d*cleanBlend[model]*x+(1.0-d*cleanBlend[model])*base
        +0.055*d*asymmetry[model]*base*base);
}
static double simpsonProfile(double lo,double hi,double d,int model){
    const int n=4000;const double h=(hi-lo)/n;double s=profileRef(lo,d,model)+profileRef(hi,d,model);
    for(int i=1;i<n;++i)s+=(i&1?4.0:2.0)*profileRef(lo+i*h,d,model);
    return s*h/(3*(hi-lo));
}
static double interpolatedProfileRef(double x,double d,double m){
    const int lo=static_cast<int>(m),hi=lo<5?lo+1:lo;const double t=m-lo,f=t*t*(3.0-2.0*t);
    return profileRef(x,d,lo)*(1.0-f)+profileRef(x,d,hi)*f;
}
static double simpsonModelRamp(double x0,double x1,double d0,double d1,double m0,double m1){
    const int n=20000;const double h=1.0/n;double sum=interpolatedProfileRef(x0,d0,m0)+interpolatedProfileRef(x1,d1,m1);
    for(int i=1;i<n;++i){
        const double t=i*h, m=m0+(m1-m0)*t, d=d0+(d1-d0)*t, x=x0+(x1-x0)*t;
        sum+=(i&1?4.0:2.0)*interpolatedProfileRef(x,d,m);
    }
    return sum*h/3.0;
}

int main(){
    const double ds[]={0,0.001,0.05,0.2,0.5,0.75,1};
    // Drive adds a restrained even-harmonic component without changing the
    // clean path; the transfer is intentionally asymmetric only above zero Drive.
    if(stratt::dsp::CircuitAdaa::staticTransfer(0.5,0.0)!=0.5)return 9;
    if(std::fabs(stratt::dsp::CircuitAdaa::staticTransfer(0.5,1.0)
                +stratt::dsp::CircuitAdaa::staticTransfer(-0.5,1.0))<1.0e-4)return 10;
    for(double d:ds)for(int i=0;i<=1000;++i){
        const double x=-64+128.0*i/1000,h=1e-5*std::max(1.0,std::fabs(x));
        const double deriv=(stratt::dsp::CircuitAdaa::antiderivative(x+h,d)-stratt::dsp::CircuitAdaa::antiderivative(x-h,d))/(2*h);
        if(std::fabs(deriv-ref(x,d))>2e-6*std::max(1.0,std::fabs(ref(x,d)))){std::fprintf(stderr,"primitive mismatch d=%g x=%g\n",d,x);return 1;}
    }
    for(int j=0;j<7;++j)for(int i=0;i<120;++i){
        const double a=i*0.6180339887498949+0.13*j,b=i*0.414213562373095+0.21*j;
        const double x=-64+128*(a-std::floor(a)),p=-64+128*(b-std::floor(b)),d=ds[j];
        if(std::fabs(x-p)<1e-5)continue;
        stratt::dsp::CircuitAdaa stage;stage.process(static_cast<float>(p),static_cast<float>(d));
        const double actual=stage.process(static_cast<float>(x),static_cast<float>(d));
        const double expected=d==0.0?ref(x,d):simpson(std::min(x,p),std::max(x,p),d);
        if(std::fabs(actual-expected)>2e-5){std::fprintf(stderr,"ADAA mismatch d=%g x=%g p=%g\n",d,x,p);return 2;}
    }
    // Drive automation integrates the interpolated input and parameter path.
    const double ramps[][4]={
        {-1.2,0.9,0.0,1.0},{0.4,-0.6,0.2,0.9},{0.8,0.1,0.95,0.1},
        {-0.03,0.04,0.1,0.85},{0.7,0.7,0.0,1.0},{-0.8,0.6,0.6,0.600001},
        {-60.765, -3.066, 0.00159, 0.95517},{24.05,62.04,0.92265,0.01067}
    };
    for(const auto &r:ramps){
        stratt::dsp::CircuitAdaa stage;
        stage.process(static_cast<float>(r[0]),static_cast<float>(r[2]));
        const double actual=stage.process(static_cast<float>(r[1]),static_cast<float>(r[3]));
        const double expected=simpsonVariable(r[0],r[1],r[2],r[3]);
        if(std::fabs(actual-expected)>2.0e-6){
            std::fprintf(stderr,"automated ADAA mismatch x=%g->%g drive=%g->%g actual=%g expected=%g\n",
                r[0],r[1],r[2],r[3],actual,expected);return 7;
        }
    }
    // Deterministic full-range automation sweep: independently integrate the
    // input/Drive trajectory and guard adaptive quadrature accuracy at high levels.
    for(int i=0;i<48;++i){
        const double x0=-64.0+static_cast<double>((i*37)%129);
        const double x1=-64.0+static_cast<double>((i*53+17)%129);
        const double d0=static_cast<double>((i*17)%101)/100.0;
        const double d1=static_cast<double>((i*43+11)%101)/100.0;
        if(std::fabs(d1-d0)<1.0e-5) continue;
        stratt::dsp::CircuitAdaa stage;
        stage.process(static_cast<float>(x0),static_cast<float>(d0));
        const double actual=stage.process(static_cast<float>(x1),static_cast<float>(d1));
        const double expected=simpsonVariable(x0,x1,d0,d1);
        if(std::fabs(actual-expected)>2.0e-6){
            std::fprintf(stderr,"adaptive automation mismatch x=%g->%g drive=%g->%g actual=%g expected=%g\\n",
                x0,x1,d0,d1,actual,expected);return 8;
        }
    }
    for(double d:ds){stratt::dsp::CircuitAdaa s;const float x=.375f;s.process(x,static_cast<float>(d));
        const float y=s.process(x+1e-7f,static_cast<float>(d));if(!std::isfinite(y)||std::fabs(y-ref(x,d))>2e-5)return 3;}
    stratt::dsp::CircuitAdaa s;if(s.process(.375f,0)!=.375f)return 4;
    if(s.process(std::numeric_limits<float>::quiet_NaN(),1)!=0)return 5;
    if(!std::isfinite(s.process(.25f,1)))return 6;
    // Six circuit families expose distinct curves while retaining exact clean bypass.
    for(int model=0;model<6;++model){
        for(int i=0;i<=500;++i){
            const double x=-8.0+16.0*i/500.0,d=0.73,h=1.0e-5*std::max(1.0,std::fabs(x));
            const double derivative=(stratt::dsp::CircuitAdaa::antiderivative(x+h,d,model)-
                stratt::dsp::CircuitAdaa::antiderivative(x-h,d,model))/(2*h);
            if(std::fabs(derivative-profileRef(x,d,model))>3.0e-6*std::max(1.0,std::fabs(profileRef(x,d,model)))) return 13;
        }
        stratt::dsp::CircuitAdaa stage;
        const double p=-1.37,x=2.19,d=0.68;
        stage.process(static_cast<float>(p),static_cast<float>(d),static_cast<float>(model));
        const double actual=stage.process(static_cast<float>(x),static_cast<float>(d),static_cast<float>(model));
        const double expected=simpsonProfile(std::min(p,x),std::max(p,x),d,model);
        if(std::fabs(actual-expected)>2.0e-5) return 14;
        if(stratt::dsp::CircuitAdaa::staticTransfer(0.7,0.0,model)!=0.7) return 15;
        double inputPower=0.0,outputPower=0.0;
        for(int n=0;n<8192;++n){
            const double sample=0.5*std::sin(2.0*3.14159265358979323846*997.0*n/48000.0);
            const double shaped=stratt::dsp::CircuitAdaa::staticTransfer(sample,1.0,model);
            inputPower+=sample*sample; outputPower+=shaped*shaped;
        }
        const double rmsRatio=std::sqrt(outputPower/inputPower);
        if(!std::isfinite(rmsRatio)||rmsRatio<0.45||rmsRatio>0.95) return 17;
    }
    // Changing Drive model and amount is integrated across the parameter trajectory.
    {
        stratt::dsp::CircuitAdaa stage;
        stage.process(-0.9f,0.12f,0.2f);
        const double actual=stage.process(1.3f,0.91f,4.7f);
        const double expected=simpsonModelRamp(-0.9,1.3,0.12,0.91,0.2,4.7);
        if(std::fabs(actual-expected)>2.5e-6){
            std::fprintf(stderr,"model-ramp ADAA mismatch actual=%.12g expected=%.12g error=%.12g\\n",actual,expected,std::fabs(actual-expected));return 16;
        }
    }
    std::puts("StrattTrack six-profile Drive ADAA, automation integration and numerical stability OK");return 0;
}
