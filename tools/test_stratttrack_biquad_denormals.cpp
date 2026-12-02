#include "dsp_numerics.h"
#include <cassert>
#include <cmath>
#include <limits>

int main()
{
    using stratt::dsp::flushDenormal;
    assert(flushDenormal(0.0f)==0.0f);
    assert(flushDenormal(1.0e-31f)==0.0f);
    assert(flushDenormal(-1.0e-31f)==0.0f);
    assert(flushDenormal(std::numeric_limits<float>::denorm_min())==0.0f);
    assert(flushDenormal(-std::numeric_limits<float>::denorm_min())==0.0f);
    assert(flushDenormal(0.999e-30f)==0.0f);
    assert(flushDenormal(-0.999e-30f)==0.0f);
    assert(flushDenormal(1.0e-30f)==1.0e-30f);
    assert(flushDenormal(-1.0e-30f)==-1.0e-30f);
    assert(flushDenormal(1.0e-29f)==1.0e-29f);
    assert(flushDenormal(-1.0e-29f)==-1.0e-29f);
    assert(std::isnan(flushDenormal(std::numeric_limits<float>::quiet_NaN())));
    assert(std::isinf(flushDenormal(std::numeric_limits<float>::infinity())));
    assert(std::isinf(flushDenormal(-std::numeric_limits<float>::infinity())));
}
