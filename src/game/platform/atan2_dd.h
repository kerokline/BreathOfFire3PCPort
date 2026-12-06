// atan2 of two floats in double-double arithmetic: the angle Math_Ratan2
// (gte.cpp, Capcom's 0x5A7A70) takes from the x87's fpatan, without the x87
// (the x87 round, wave X1, unit X1-s; the form is unit X0-r's,
// docs/x87-yield-round.md 8.2).
//
// Why not libm's atan2: Capcom's code rounds fpatan's 64-bit result to 53
// bits, multiplies twice and truncates, so the integer depends on the angle's
// last bits wherever the scaled angle lies near a whole number. libm's atan2
// is the system's function (on Windows the operating system's), and nothing
// promises its last bit. This computes the angle to about 104 bits, from
// IEEE-754 double +, -, *, / and sqrt alone (each correctly rounded on every
// target), so its `hi` is the angle rounded to 53 bits on every target alike.
// X0-r swept it against the x87 sequence on this desktop: every integer pair
// in [-32768, 32768]^2, 20 M random floats, and every float pair near one of
// the integer's 2049 turns (pairs64.list, 641,104 inputs): 0 differ, and no
// float pair lies within 1.73 of a 53-bit ulp of a turn, the margin the
// proof rests on (fpatan measured within 0.62 of a 64-bit ulp; measured, not
// proved, on one processor).
//
// What the arithmetic needs from the build: double operations rounded to 53
// bits one by one (FLT_EVAL_METHOD 0: SSE2 on i686 and x86-64, NEON on ARM64)
// and no contraction of a * b + c into a fused multiply-add
// (-ffp-contract=off, CMakeLists.txt): the error-free transforms below
// (TwoSum, TwoProd) are exact only then. No `long double`, no fma, no libm
// but std::sqrt.
//
// The constants: pi as a double-double (hi the double nearest pi, lo the
// double nearest pi - hi), arithmetic facts (the script that derives them is
// in the unit's report); the series' coefficients 1 / (2k + 1) are computed by
// the compiler from the same Div below (constexpr), so there is no table to
// initialise at start-up and nothing for two threads to race on.
#pragma once

#include <cmath>
#include <cstdint>

namespace bof3::x87::dd {

// A value hi + lo with |lo| <= half an ulp of hi.
struct DD {
    double hi, lo;
};

// The error-free transforms (Knuth's TwoSum, Dekker's Split and TwoProd).
constexpr DD TwoSum(double a, double b) {
    const double s = a + b;
    const double bb = s - a;
    const double e = (a - (s - bb)) + (b - bb);
    return {s, e};
}
constexpr DD QuickTwoSum(double a, double b) {   // |a| >= |b|
    const double s = a + b;
    const double e = b - (s - a);
    return {s, e};
}
constexpr void Split(double a, double& h, double& l) {
    const double t = 134217729.0 * a;   // 2^27 + 1
    h = t - (t - a);
    l = a - h;
}
constexpr DD TwoProd(double a, double b) {
    const double p = a * b;
    double ah = 0.0, al = 0.0, bh = 0.0, bl = 0.0;
    Split(a, ah, al);
    Split(b, bh, bl);
    const double e = ((ah * bh - p) + ah * bl + al * bh) + al * bl;
    return {p, e};
}

constexpr DD Add(DD a, DD b) {
    DD s = TwoSum(a.hi, b.hi);
    const DD t = TwoSum(a.lo, b.lo);
    s.lo += t.hi;
    s = QuickTwoSum(s.hi, s.lo);
    s.lo += t.lo;
    return QuickTwoSum(s.hi, s.lo);
}
constexpr DD Neg(DD a) { return {-a.hi, -a.lo}; }
constexpr DD Sub(DD a, DD b) { return Add(a, Neg(b)); }
constexpr DD Mul(DD a, DD b) {
    DD p = TwoProd(a.hi, b.hi);
    p.lo += a.hi * b.lo + a.lo * b.hi;
    return QuickTwoSum(p.hi, p.lo);
}
constexpr DD MulD(DD a, double b) {
    DD p = TwoProd(a.hi, b);
    p.lo += a.lo * b;
    return QuickTwoSum(p.hi, p.lo);
}
constexpr DD Div(DD a, DD b) {
    const double q1 = a.hi / b.hi;
    DD r = Sub(a, MulD(b, q1));
    const double q2 = r.hi / b.hi;
    r = Sub(r, MulD(b, q2));
    const double q3 = r.hi / b.hi;
    return Add(QuickTwoSum(q1, q2), DD{q3, 0.0});
}
inline DD Sqrt(DD a) {   // a > 0; std::sqrt is correctly rounded on every target (IEEE 754)
    const double x = std::sqrt(a.hi);
    const DD r = Sub(a, TwoProd(x, x));
    return QuickTwoSum(x, r.hi / (2.0 * x));
}
constexpr DD Half(DD a) { return {a.hi * 0.5, a.lo * 0.5}; }

// pi: 0x400921FB54442D18 + 0x3CA1A62633145C07, within 2^-108 of it.
constexpr DD kPi = {0x1.921fb54442d18p+1, 0x1.1a62633145c07p-53};

// 1 / (2k + 1) for the series, k = 0..25, by Div at compile time.
struct InverseOdd {
    DD v[26];
    constexpr InverseOdd() : v{} {
        for (int k = 0; k < 26; ++k) v[k] = Div(DD{1.0, 0.0}, DD{2.0 * k + 1.0, 0.0});
    }
};
inline constexpr InverseOdd kInverseOdd{};

// atan(r) for |r| <= tan(pi / 16) ~ 0.199 (after two halvings): the Taylor
// series to r^51, 26 terms, which reaches 2^-110 there.
inline DD AtanSeries(DD r) {
    const DD r2 = Mul(r, r);
    DD s = kInverseOdd.v[25];
    for (int k = 24; k >= 0; --k) s = Sub(kInverseOdd.v[k], Mul(r2, s));
    return Mul(r, s);
}
// tan(theta / 2) from tan(theta): r / (1 + sqrt(1 + r^2)).
inline DD HalfAngle(DD r) {
    const DD one = {1.0, 0.0};
    return Div(r, Add(one, Sqrt(Add(one, Mul(r, r)))));
}
// atan(r) for 0 <= r <= 1.
inline DD AtanUnit(DD r) {
    if (r.hi == 0.0) return r;
    return MulD(AtanSeries(HalfAngle(HalfAngle(r))), 4.0);
}

// atan2(y, x) of two floats, as fpatan gives it for every pair but NaN: the
// signed zeros, the infinities and the axes by their exact values. A NaN in
// either gives a NaN (whatever its bits: Math_Ratan2's _ftol makes 0 of any).
inline DD Atan2(float yf, float xf) {
    const double y = yf, x = xf;
    if (y != y || x != x) return {y + x, 0.0};
    const bool yneg = std::signbit(y), xneg = std::signbit(x);
    const double ay = std::fabs(y), ax = std::fabs(x);
    DD th;
    if (ay == 0.0) th = xneg ? kPi : DD{0.0, 0.0};
    else if (std::isinf(ay) && std::isinf(ax)) th = xneg ? MulD(Half(Half(kPi)), 3.0) : Half(Half(kPi));
    else if (std::isinf(ay) || ax == 0.0) th = Half(kPi);
    else if (std::isinf(ax)) th = xneg ? kPi : DD{0.0, 0.0};
    else {
        if (ay <= ax) th = AtanUnit(Div(DD{ay, 0.0}, DD{ax, 0.0}));
        else th = Sub(Half(kPi), AtanUnit(Div(DD{ax, 0.0}, DD{ay, 0.0})));
        if (xneg) th = Sub(kPi, th);
    }
    if (yneg) th = Neg(th);
    return th;
}

}  // namespace bof3::x87::dd
