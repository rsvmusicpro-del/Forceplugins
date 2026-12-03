// ADAA Drive engine with six continuously interpolated circuit families.
// Original MIT-licensed transfer curves; no proprietary hardware or plugin code.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"
namespace stratt { namespace dsp {
class CircuitAdaa {
public:
    void reset(){previous_=previousDrive_=previousModel_=0.0;hasPrevious_=false;}
    static double staticTransfer(double x,double drive,double model=0.0){
        const double d=clampDrive(drive), m=clampModel(model);
        const int lo=static_cast<int>(m), hi=lo<5?lo+1:lo;
        const double t=m-static_cast<double>(lo), f=t*t*(3.0-2.0*t);
        return profileTransfer(x,d,lo)*(1.0-f)+profileTransfer(x,d,hi)*f;
    }
    static double antiderivative(double x,double drive,double model=0.0){
        const double d=clampDrive(drive), m=clampModel(model);
        const int lo=static_cast<int>(m), hi=lo<5?lo+1:lo;
        const double t=m-static_cast<double>(lo), f=t*t*(3.0-2.0*t);
        return profilePrimitive(x,d,lo)*(1.0-f)+profilePrimitive(x,d,hi)*f;
    }
    float process(float input,float drive,float model=0.0f){
        if(!std::isfinite(input)){reset();return 0.0f;}
        const double x=std::max(-64.0,std::min(64.0,static_cast<double>(input)));
        const double d=clampDrive(drive), m=clampModel(model);
        if(!hasPrevious_){
            previous_=stratt::dsp::flushDenormal(x); previousDrive_=d; previousModel_=m;
            hasPrevious_=true;
            return stratt::dsp::flushDenormal(static_cast<float>(staticTransfer(x,d,m)));
        }
        const double driveDelta=d-previousDrive_, modelDelta=m-previousModel_;
        const double driveScale=std::max(1.0,std::max(std::fabs(d),std::fabs(previousDrive_)));
        double y;
        if(d<=1.0e-12 && previousDrive_<=1.0e-12){
            y=x; // exact clean identity, independent of previous input and model selection
        }else if(std::fabs(driveDelta)>1.0e-5*driveScale || std::fabs(modelDelta)>1.0e-5){
            y=variableDriveAverage(previous_,x,previousDrive_,d,previousModel_,m);
        }else{
            const double intervalDrive=0.5*(d+previousDrive_);
            const double intervalModel=0.5*(m+previousModel_);
            const double delta=x-previous_;
            const double scale=std::max(1.0,std::max(std::fabs(x),std::fabs(previous_)));
            y=std::fabs(delta)<=1.0e-5*scale
                ?staticTransfer(0.5*(x+previous_),intervalDrive,intervalModel)
                :(antiderivative(x,intervalDrive,intervalModel)-antiderivative(previous_,intervalDrive,intervalModel))/delta;
        }
        previous_=stratt::dsp::flushDenormal(x); previousDrive_=d; previousModel_=m;
        if(!std::isfinite(y)){reset();return 0.0f;}
        return stratt::dsp::flushDenormal(static_cast<float>(y));
    }
private:
    static double clampDrive(double d){return std::isfinite(d)?std::max(0.0,std::min(1.0,d)):0.0;}
    static double clampModel(double m){return std::isfinite(m)?std::max(0.0,std::min(5.0,m)):0.0;}
    // k scales the soft-knee curvature; asym controls even-harmonic loading;
    // dry is an internal clean blend, not the existing external Circuit Mix.
    static void profile(double d,int model,double &k,double &asym,double &dry){
        static const double curvature[6]={1.0,1.15,0.82,1.65,3.8,5.4};
        static const double asymmetry[6]={1.0,2.0,0.65,0.35,0.08,2.8};
        static const double cleanBlend[6]={0.0,0.0,0.48,0.12,0.0,0.0};
        k=0.22*d*(1.0+5.0*d)*curvature[model];
        asym=0.055*d*asymmetry[model];
        dry=d*cleanBlend[model];
    }
    static double profileLevelCompensation(double d,int model){
        // Mild fixed compensation (calibrated against a 0.5-peak sine) reduces
        // misleading loudness jumps between circuits while deliberately retaining headroom.
        static const double linear[6]={0.0,0.0851,0.1076,0.1695,0.3532,0.5177};
        static const double quadratic[6]={0.0,0.1938,-0.0070,0.1498,0.3971,0.4591};
        return 1.0+linear[model]*d+quadratic[model]*d*d;
    }
    static double profileTransfer(double x,double d,int model){
        double k,asym,dry; profile(d,model,k,asym,dry);
        const double base=x/(1.0+k*std::fabs(x));
        return profileLevelCompensation(d,model)*
            (dry*x+(1.0-dry)*base+asym*base*base);
    }
    static double profilePrimitive(double x,double d,int model){
        double k,asym,dry; profile(d,model,k,asym,dry);
        const double a=std::fabs(x), z=k*a;
        double odd;
        if(k<=1.0e-12) odd=0.5*a*a;
        else if(z<0.01){
            const double g=0.5+z*(-1.0/3.0+z*(0.25+z*(-0.2+z*(1.0/6.0))));
            odd=a*a*g;
        } else odd=(z-fastLog1p(z))/(k*k);
        return profileLevelCompensation(d,model)*
            (dry*0.5*x*x+(1.0-dry)*odd+asym*squarePrimitive(x,k));
    }
    static double driveSegment(double x0,double dx,double d0,double dd,double m0,double dm,double ta,double tb){
        static const double nodes[8]={0.18343464249564980494,-0.18343464249564980494,0.52553240991632898582,-0.52553240991632898582,0.79666647741362673959,-0.79666647741362673959,0.96028985649753623168,-0.96028985649753623168};
        static const double weights[8]={0.36268378337836198297,0.36268378337836198297,0.31370664587788728734,0.31370664587788728734,0.22238103445337447054,0.22238103445337447054,0.10122853629037625915,0.10122853629037625915};
        const double mid=0.5*(ta+tb), half=0.5*(tb-ta); double sum=0.0;
        for(int i=0;i<8;++i){const double t=mid+half*nodes[i];sum+=weights[i]*staticTransfer(x0+t*dx,d0+t*dd,m0+t*dm);}
        return half*sum;
    }
    static double adaptiveDriveSegment(double x0,double dx,double d0,double dd,double m0,double dm,
                                       double ta,double tb,double coarse,int depth){
        const double mid=0.5*(ta+tb);
        const double left=driveSegment(x0,dx,d0,dd,m0,dm,ta,mid);
        const double right=driveSegment(x0,dx,d0,dd,m0,dm,mid,tb);
        const double fine=left+right, xa=x0+ta*dx, xb=x0+tb*dx;
        const double tolerance=1.0e-7*(tb-ta)*std::max(1.0,std::max(std::fabs(xa),std::fabs(xb)));
        if(depth>=2 || std::fabs(fine-coarse)<=tolerance) return fine;
        return adaptiveDriveSegment(x0,dx,d0,dd,m0,dm,ta,mid,left,depth+1)+
               adaptiveDriveSegment(x0,dx,d0,dd,m0,dm,mid,tb,right,depth+1);
    }
    static double variableDriveAverage(double x0,double x1,double d0,double d1,double m0,double m1){
        const double dx=x1-x0,dd=d1-d0,dm=m1-m0;
        if((x0<0.0&&x1>0.0)||(x0>0.0&&x1<0.0)){
            const double crossing=-x0/dx;
            return adaptiveDriveSegment(x0,dx,d0,dd,m0,dm,0.0,crossing,
                driveSegment(x0,dx,d0,dd,m0,dm,0.0,crossing),0)+
                   adaptiveDriveSegment(x0,dx,d0,dd,m0,dm,crossing,1.0,
                driveSegment(x0,dx,d0,dd,m0,dm,crossing,1.0),0);
        }
        return adaptiveDriveSegment(x0,dx,d0,dd,m0,dm,0.0,1.0,
            driveSegment(x0,dx,d0,dd,m0,dm,0.0,1.0),0);
    }
    static double fastLog1p(double z){
        int e=0; double m=std::frexp(1.0+z,&e); m*=2.0; --e;
        const double t=(m-1.0)/(m+1.0), t2=t*t;
        const double lm=2.0*t*(1.0+t2*(1.0/3.0+t2*(1.0/5.0+t2*(1.0/7.0+t2*(1.0/9.0+t2*(1.0/11.0+t2*(1.0/13.0)))))));
        return static_cast<double>(e)*0.69314718055994530942+lm;
    }
    static double squarePrimitive(double x,double k){
        const double a=std::fabs(x); if(a==0.0)return 0.0;
        if(k<=1.0e-12)return std::copysign(a*a*a/3.0,x);
        const double z=k*a; double value;
        if(z<0.1){
            const double z2=z*z,z3=z2*z,z4=z3*z,z5=z4*z,z6=z5*z;
            value=a*a*a*(1.0/3.0-z/2.0+3.0*z2/5.0-2.0*z3/3.0+5.0*z4/7.0-3.0*z5/4.0+7.0*z6/9.0);
        }else value=(z-2.0*fastLog1p(z)+z/(1.0+z))/(k*k*k);
        return std::copysign(value,x);
    }
    double previous_=0.0,previousDrive_=0.0,previousModel_=0.0;
    bool hasPrevious_=false;
};
}} // namespace stratt::dsp
