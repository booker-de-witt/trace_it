#ifndef COLOR_H
#define COLOR_H

#include "vec3.h"
#include "interval.h"
#include <iostream>

using color = vec3;

// Apply gamma 2.0 correction (linear → display)
inline double linear_to_gamma(double linear)
{
    return (linear > 0.0) ? std::sqrt(linear) : 0.0;
}

// Write a single pixel's color to an output stream as PPM RGB bytes.
inline void write_color(std::ostream& out, const color& pixel_color)
{
    double r = linear_to_gamma(pixel_color.x());
    double g = linear_to_gamma(pixel_color.y());
    double b = linear_to_gamma(pixel_color.z());

    static const interval intensity(0.000, 0.999);
    out << static_cast<int>(256 * intensity.clamp(r)) << ' '
        << static_cast<int>(256 * intensity.clamp(g)) << ' '
        << static_cast<int>(256 * intensity.clamp(b)) << '\n';
}

#endif // COLOR_H
