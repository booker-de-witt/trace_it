#ifndef RTWEEKEND_H
#define RTWEEKEND_H

#include <cmath>
#include <iostream>
#include <limits>
#include <memory>
#include <random>

// ---------------------------------------------------------------------------
// C++ std usings
// ---------------------------------------------------------------------------
using std::make_shared;
using std::shared_ptr;

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
constexpr double infinity = std::numeric_limits<double>::infinity();
constexpr double pi       = 3.1415926535897932385;

// ---------------------------------------------------------------------------
// Utility functions
// ---------------------------------------------------------------------------
inline double degrees_to_radians(double degrees)
{
    return degrees * pi / 180.0;
}

// Thread-local Mersenne Twister — each thread has its own independent PRNG.
// This eliminates the global mutex that std::rand() holds, which is a major
// bottleneck in multithreaded rendering.
inline double random_double()
{
    static std::uniform_real_distribution<double> dist(0.0, 1.0);
    thread_local static std::mt19937 gen(std::random_device{}());
    return dist(gen);
}

inline double random_double(double min, double max)
{
    return min + (max - min) * random_double();
}

// ---------------------------------------------------------------------------
// Common headers (order matters — vec3 before ray before everything else)
// ---------------------------------------------------------------------------
#include "vec3.h"
#include "ray.h"
#include "interval.h"
#include "color.h"

#endif // RTWEEKEND_H
