/*
    The system actions of Libraries.Compute.Math. It keeps no data. Most use the
    platform's C library, so the last digit can differ from one platform to
    another.
*/
#include "SystemActions.h"

/* Declared by hand, so that no platform's C headers are needed. */
double sin(double value);
double cos(double value);
double tan(double value);
double sinh(double value);
double cosh(double value);
double tanh(double value);
double asin(double value);
double acos(double value);
double atan(double value);
double log(double value);
double log10(double value);
double exp(double value);
double atan2(double y, double x);
double pow(double value, double power);

/* What an angle is multiplied by to change its unit. */
#define RADIANS_IN_DEGREE 0.017453292519943295
#define DEGREES_IN_RADIAN 57.29577951308232
#define HALF 0.5
/* The bytecode target rounds to a 64-bit integer first, so the result is never
   past these. They're 2 to the power of 63, and its negative. */
#define LARGEST_ROUNDED 9223372036854775808.0
#define SMALLEST_ROUNDED -9223372036854775808.0

double Libraries_Compute_Math_Floor_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return __builtin_floor(value);
}

double Libraries_Compute_Math_Ceiling_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return __builtin_ceil(value);
}

double Libraries_Compute_Math_Sine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return sin(value);
}

double Libraries_Compute_Math_Cosine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return cos(value);
}

double Libraries_Compute_Math_Tangent_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return tan(value);
}

double Libraries_Compute_Math_HyperbolicSine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return sinh(value);
}

double Libraries_Compute_Math_HyperbolicCosine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return cosh(value);
}

double Libraries_Compute_Math_HyperbolicTangent_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return tanh(value);
}

double Libraries_Compute_Math_InverseSine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return asin(value);
}

double Libraries_Compute_Math_InverseCosine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return acos(value);
}

double Libraries_Compute_Math_InverseTangent_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return atan(value);
}

double Libraries_Compute_Math_InverseTangent_number_number(void *me, ObjectData *data, double x, double y, ErrorPlace *errorPlace) {
    return atan2(y, x);
}

/* These three use the same formulas as the bytecode target. */
double Libraries_Compute_Math_InverseHyperbolicSine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return log(__builtin_sqrt(value * value + 1) + value);
}

double Libraries_Compute_Math_InverseHyperbolicCosine_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return log(__builtin_sqrt(value * value - 1) + value);
}

double Libraries_Compute_Math_InverseHyperbolicTangent_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return HALF * (log(1 + value) - log(1 - value));
}

double Libraries_Compute_Math_Logarithm_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return log10(value);
}

double Libraries_Compute_Math_NaturalLogarithm_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return log(value);
}

double Libraries_Compute_Math_SquareRoot_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    return __builtin_sqrt(value);
}

/* A value halfway between two integers goes up to the larger one. */
double Libraries_Compute_Math_Round_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    if (value != value) {
        return 0;
    }
    double lower = __builtin_floor(value);
    double rounded = value - lower >= HALF ? lower + 1 : lower;
    if (rounded >= LARGEST_ROUNDED) {
        return LARGEST_ROUNDED;
    }
    if (rounded <= SMALLEST_ROUNDED) {
        return SMALLEST_ROUNDED;
    }
    /* Adding 0 turns -0.0 into 0.0. */
    return rounded + 0.0;
}

/* A value halfway between two integers goes to the even one. */
double Libraries_Compute_Math_RoundToNearestInteger_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    double lower = __builtin_floor(value);
    double rest = value - lower;
    if (rest > HALF) {
        /* This keeps the sign of a small negative value. */
        return lower == -1 ? -0.0 : lower + 1;
    }
    if (rest < HALF) {
        return lower;
    }
    /* Half of an even number has nothing after the point. This is also where
       something that isn't a number ends up. */
    double half = lower * HALF;
    return __builtin_floor(half) == half ? lower : lower + 1;
}

/* C says that 1 to any power is 1, even if the power isn't a number. On the
   other targets, neither that nor 1 or -1 to an infinite power is a number. */
double Libraries_Compute_Math_RaiseToPower_number_number(void *me, ObjectData *data, double value, double power, ErrorPlace *errorPlace) {
    if (power != power || (__builtin_fabs(value) == 1 && __builtin_isinf(power))) {
        return __builtin_nan("");
    }
    return pow(value, power);
}

double Libraries_Compute_Math_RaiseNaturalNumberToPower_number(void *me, ObjectData *data, double power, ErrorPlace *errorPlace) {
    return exp(power);
}

double Libraries_Compute_Math_DegreesToRadians_number(void *me, ObjectData *data, double degrees, ErrorPlace *errorPlace) {
    return degrees * RADIANS_IN_DEGREE;
}

double Libraries_Compute_Math_RadiansToDegrees_number(void *me, ObjectData *data, double radians, ErrorPlace *errorPlace) {
    return radians * DEGREES_IN_RADIAN;
}
