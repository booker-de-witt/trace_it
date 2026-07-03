#ifndef INTERVAL_H
#define INTERVAL_H

#include <limits>

constexpr double _inf = std::numeric_limits<double>::infinity();

class interval
{
public:
    double min, max;

    // Default: empty interval (max < min)
    interval() : min(+_inf), max(-_inf) {}
    interval(double min, double max) : min(min), max(max) {}

    double size()                const { return max - min; }
    bool   contains(double x)   const { return min <= x && x <= max; }
    bool   surrounds(double x)  const { return min <  x && x <  max; }

    double clamp(double x) const
    {
        if (x < min) return min;
        if (x > max) return max;
        return x;
    }

    static const interval empty;
    static const interval universe;
};

inline const interval interval::empty   = interval(+_inf, -_inf);
inline const interval interval::universe = interval(-_inf, +_inf);

#endif // INTERVAL_H
