# StrattTrack Valve supply-sag approximation

The fixed Valve stage includes a small residual-only supply-memory term. A smoothed programme-level envelope charges with an 18 ms attack and recovers with a 180 ms release. It reduces only the generated nonlinear harmonic residual; the clean programme path remains untouched.

This is a low-cost behavioral approximation inspired by output-stage supply sag, **not** a SPICE model, a measured circuit clone or a claim of exact tube hardware identity.

Its coefficients are calculated in `prepare()`. Tests cover clean-path transparency, residual-only operation, sustained-level compression, recovery, numerical finiteness and channel-state isolation.
