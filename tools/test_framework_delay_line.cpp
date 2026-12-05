// Regression tests for DelayLine size arithmetic and safe unprepared/boundary reads.
#include "dsp/delay_line.h"

#include <cassert>
#include <cmath>
#include <limits>
#include <stdexcept>

int main()
{
    {
        mpc::dsp::DelayLine line;
        assert(!line.isPrepared());
        line.write(1.0f);
        assert(line.readInt(1) == 0.0f);
        assert(line.readLinear(1.0f) == 0.0f);
        assert(line.readAllpass(1.0f) == 0.0f);
    }
    {
        mpc::dsp::DelayLine line;
        line.prepare(0);
        assert(line.isPrepared());
        assert(line.maxDelay() == 1);
        line.write(0.75f);
        assert(std::isfinite(line.readLinear(std::numeric_limits<float>::quiet_NaN())));
        assert(std::isfinite(line.readAllpass(std::numeric_limits<float>::infinity())));
    }
    {
        mpc::dsp::DelayLine line;
        line.prepare(-32);
        assert(line.maxDelay() == 1);
        line.reset();
        assert(line.readInt(100) == 0.0f);
    }
    {
        mpc::dsp::DelayLine line;
        bool rejected = false;
        try {
            line.prepare(std::numeric_limits<int>::max());
        } catch (const std::length_error&) {
            rejected = true;
        }
        assert(rejected);
        assert(!line.isPrepared());
    }
    {
        mpc::dsp::DelayLine line;
        line.prepare(32);
        line.write(1.0f);
        for (int i = 0; i < 31; ++i) line.write(0.0f);
        assert(std::fabs(line.readInt(32) - 1.0f) < 1.0e-6f);
    }
    return 0;
}
