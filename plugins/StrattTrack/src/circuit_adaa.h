// Antiderivative antialiasing for StrattTrack's Drive/Circuit saturator.
// The static transfer extends the rational curve with restrained Drive-scaled
// even harmonics. Drive automation
// is integrated over both the input and smoothed parameter trajectory.
// Adaptive Gauss-Legendre integration bounds automation cost while retaining
// accuracy for large signal/parameter excursions. The relative refinement threshold
// avoids unnecessary subdivisions when the eight-point estimate is already converged.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include "dsp_numerics.h"
namespace stratt { namespace dsp {
class CircuitAdaa {
public:
    void reset(){previous_=0.0;previousDrive_=0.0;hasPrevious_=false;}
    static double staticTransfer(double x,double drive){
        const double d=clampDrive(drive), k=0.22*d*(1.0+5.0*d);
        const double base=x/(1.0+k*std::fabs(x));
        // A small Drive-scaled even-harmonic component models asymmetric valve
        // loading. It is exactly zero at Drive=0 and remains DC-blocked downstream.
        return base+0.055*d*base*base;
    }
    static double antiderivative(double x,double drive){
        const double d=clampDrive(drive), k=0.22*d*(1.0+5.0*d);
        const double a=std::fabs(x), z=k*a;
        double oddPrimitive;
        if(k<=1.0e-12) oddPrimitive=0.5*a*a;
        else if(z<0.01){
            const double g=0.5+z*(-1.0/3.0+z*(0.25+z*(-0.2+z*(1.0/6.0))));
            oddPrimitive=a*a*g;
        } else oddPrimitive=(z-fastLog1p(z))/(k*k);
        // Integral of (x / (1 + k|x|))^2 is odd; include it in the
        // ADAA primitive so even harmonics are antialiased as well.
        return oddPrimitive+0.055*d*squarePrimitive(x,k);
    }
    float process(float input,float drive){
        if(!std::isfinite(input)){reset();return 0.0f;}
        const double x=std::max(-64.0,std::min(64.0,static_cast<double>(input)));
        const double d=clampDrive(drive);
        if(!hasPrevious_){
            previous_=stratt::dsp::flushDenormal(x);
            previousDrive_=d;
            hasPrevious_=true;
            return stratt::dsp::flushDenormal(static_cast<float>(staticTransfer(x,d)));
        }
        const double driveDelta=d-previousDrive_;
        const double driveScale=std::max(1.0,std::max(std::fabs(d),std::fabs(previousDrive_)));
        double y;
        if(std::fabs(driveDelta)>1.0e-5*driveScale){
            // Integrate the time-varying transfer with adaptive 8-point
            // Gauss-Legendre quadrature. Split at x=0, where |x| changes branch.
            y=variableDriveAverage(previous_,x,previousDrive_,d);
        }else{
            // Midpoint Drive removes first-order automation bias while retaining
            // the analytic, low-cost ADAA path for steady controls.
            const double intervalDrive=0.5*(d+previousDrive_);
            const double k=0.22*intervalDrive*(1.0+5.0*intervalDrive);
            if(k<=1.0e-12) y=x; // exact clean transfer when both endpoints are bypassed
            else{
                const double delta=x-previous_;
                const double scale=std::max(1.0,std::max(std::fabs(x),std::fabs(previous_)));
                y=std::fabs(delta)<=1.0e-5*scale
                    ?staticTransfer(0.5*(x+previous_),intervalDrive)
                    :(antiderivative(x,intervalDrive)-antiderivative(previous_,intervalDrive))/delta;
            }
        }
        previous_=stratt::dsp::flushDenormal(x);
        previousDrive_=d;
        if(!std::isfinite(y)){reset();return 0.0f;}
        return stratt::dsp::flushDenormal(static_cast<float>(y));
    }
private:
    static double clampDrive(double d){return std::isfinite(d)?std::max(0.0,std::min(1.0,d)):0.0;}
    static double driveSegment(double x0,double dx,double d0,double dd,double ta,double tb){
        static const double nodes[8]={0.18343464249564980494,-0.18343464249564980494,
                                      0.52553240991632898582,-0.52553240991632898582,
                                      0.79666647741362673959,-0.79666647741362673959,
                                      0.96028985649753623168,-0.96028985649753623168};
        static const double weights[8]={0.36268378337836198297,0.36268378337836198297,
                                        0.31370664587788728734,0.31370664587788728734,
                                        0.22238103445337447054,0.22238103445337447054,
                                        0.10122853629037625915,0.10122853629037625915};
        const double mid=0.5*(ta+tb), half=0.5*(tb-ta);
        double sum=0.0;
        for(int i=0;i<8;++i){
            const double t=mid+half*nodes[i];
            sum+=weights[i]*staticTransfer(x0+t*dx,d0+t*dd);
        }
        return half*sum;
    }
    static double adaptiveDriveSegment(double x0,double dx,double d0,double dd,
                                       double ta,double tb,double coarse,int depth){
        const double mid=0.5*(ta+tb);
        const double left=driveSegment(x0,dx,d0,dd,ta,mid);
        const double right=driveSegment(x0,dx,d0,dd,mid,tb);
        const double fine=left+right;
        const double xa=x0+ta*dx, xb=x0+tb*dx;
        const double tolerance=1.0e-7*(tb-ta)*
            std::max(1.0,std::max(std::fabs(xa),std::fabs(xb)));
        // At depth two, one interval evaluates at most 56 transfers: 48
        // in recursive refinements plus its initial coarse estimate. A zero-crossing
        // split can require two intervals, so the hard worst case is 112 per channel.
        if(depth>=2 || std::fabs(fine-coarse)<=tolerance) return fine;
        return adaptiveDriveSegment(x0,dx,d0,dd,ta,mid,left,depth+1)+
               adaptiveDriveSegment(x0,dx,d0,dd,mid,tb,right,depth+1);
    }
    static double variableDriveAverage(double x0,double x1,double d0,double d1){
        const double dx=x1-x0, dd=d1-d0;
        // Splitting at the transfer's |x| cusp improves convergence without
        // subdividing ordinary low-level automation into a fixed number of slices.
        if((x0<0.0 && x1>0.0)||(x0>0.0 && x1<0.0)){
            const double crossing=-x0/dx;
            return adaptiveDriveSegment(x0,dx,d0,dd,0.0,crossing,
                       driveSegment(x0,dx,d0,dd,0.0,crossing),0)+
                   adaptiveDriveSegment(x0,dx,d0,dd,crossing,1.0,
                       driveSegment(x0,dx,d0,dd,crossing,1.0),0);
        }
        return adaptiveDriveSegment(x0,dx,d0,dd,0.0,1.0,
            driveSegment(x0,dx,d0,dd,0.0,1.0),0);
    }
    // frexp range reduction keeps |t| <= 1/3; atanh terms through t^13
    // approximate log1p to better than 1.3e-8 across the supported range.
    static double fastLog1p(double z){
        int e=0; double m=std::frexp(1.0+z,&e); m*=2.0; --e;
        const double t=(m-1.0)/(m+1.0), t2=t*t;
        const double lm=2.0*t*(1.0+t2*(1.0/3.0+t2*(1.0/5.0+t2*(1.0/7.0
            +t2*(1.0/9.0+t2*(1.0/11.0+t2*(1.0/13.0)))))));
        return static_cast<double>(e)*0.69314718055994530942+lm;
    }
    static double squarePrimitive(double x,double k){
        const double a=std::fabs(x);
        if(a==0.0) return 0.0;
        if(k<=1.0e-12) return std::copysign(a*a*a/3.0,x);
        const double z=k*a;
        double value;
        if(z<0.1){
            // Integral t^2/(1+k*t)^2 dt, expanded without cancellation.
            const double z2=z*z, z3=z2*z, z4=z3*z, z5=z4*z, z6=z5*z;
            value=a*a*a*(1.0/3.0-z/2.0+3.0*z2/5.0-2.0*z3/3.0
                +5.0*z4/7.0-3.0*z5/4.0+7.0*z6/9.0);
        } else {
            value=(z-2.0*fastLog1p(z)+z/(1.0+z))/(k*k*k);
        }
        return std::copysign(value,x);
    }
    double previous_=0.0,previousDrive_=0.0;
    bool hasPrevious_=false;
};
}} // namespace stratt::dsp
