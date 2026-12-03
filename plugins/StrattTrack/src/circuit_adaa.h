// Antiderivative antialiasing for StrattTrack's Drive/Circuit saturator.
// The static transfer extends the rational curve with restrained Drive-scaled
// even harmonics. Drive automation
// is integrated over both the input and smoothed parameter trajectory.
// Adaptive Gauss-Legendre integration bounds automation cost while retaining
// accuracy for large signal/parameter excursions. The relative refinement threshold
// avoids unnecessary subdivisions when the five-point estimate is already converged.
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
            // Integrate the time-varying transfer with adaptive 5-point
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
        static const double nodes[5]={0.0,0.53846931010568309104,-0.53846931010568309104,
                                      0.90617984593866399280,-0.90617984593866399280};
        static const double weights[5]={0.56888888888888888889,0.47862867049936646804,
                                        0.47862867049936646804,0.23692688505618908751,
                                        0.23692688505618908751};
        const double mid=0.5*(ta+tb), half=0.5*(tb-ta);
        double sum=0.0;
        for(int i=0;i<5;++i){
            const double t=mid+half*nodes[i];
            sum+=weights[i]*staticTransfer(x0+t*dx,d0+t*dd);
        }
        return half*sum;
    }
    static double driveSegment3(double x0,double dx,double d0,double dd,double ta,double tb){
        static const double nodes[3]={0.0,0.77459666924148337704,-0.77459666924148337704};
        static const double weights[3]={0.88888888888888888889,0.55555555555555555556,
                                        0.55555555555555555556};
        const double mid=0.5*(ta+tb), half=0.5*(tb-ta);
        double sum=0.0;
        for(int i=0;i<3;++i){
            const double t=mid+half*nodes[i];
            sum+=weights[i]*staticTransfer(x0+t*dx,d0+t*dd);
        }
        return half*sum;
    }
    static double adaptiveDriveSegment(double x0,double dx,double d0,double dd,
                                       double ta,double tb,int depth){
        // A 3-point estimate is nested conceptually with the 5-point accuracy
        // check: smooth intervals need only eight transfer evaluations, rather
        // than the previous fifteen (coarse 5-point plus two refined 5-point).
        const double coarse=driveSegment3(x0,dx,d0,dd,ta,tb);
        const double fine=driveSegment(x0,dx,d0,dd,ta,tb);
        const double xa=x0+ta*dx, xb=x0+tb*dx;
        const double tolerance=1.0e-7*(tb-ta)*
            std::max(1.0,std::max(std::fabs(xa),std::fabs(xb)));
        // Depth three bounds the worst case to 120 transfer evaluations per
        // interval (15 nodes in the recursion tree, 3+5 evaluations each).
        // A zero-crossing split can require two intervals: 240 per channel max.
        if(depth>=3 || std::fabs(fine-coarse)<=tolerance) return fine;
        const double mid=0.5*(ta+tb);
        return adaptiveDriveSegment(x0,dx,d0,dd,ta,mid,depth+1)+
               adaptiveDriveSegment(x0,dx,d0,dd,mid,tb,depth+1);
    }
    static double variableDriveAverage(double x0,double x1,double d0,double d1){
        const double dx=x1-x0, dd=d1-d0;
        // Splitting at the transfer's |x| cusp improves convergence without
        // subdividing ordinary low-level automation into a fixed number of slices.
        if((x0<0.0 && x1>0.0)||(x0>0.0 && x1<0.0)){
            const double crossing=-x0/dx;
            return adaptiveDriveSegment(x0,dx,d0,dd,0.0,crossing,0)+
                   adaptiveDriveSegment(x0,dx,d0,dd,crossing,1.0,0);
        }
        return adaptiveDriveSegment(x0,dx,d0,dd,0.0,1.0,0);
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
