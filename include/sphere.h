#ifndef SPHERE_H
#define SPHERE_H

#include "hittable.h"
#include "material.h"
#include "vec3.h"
#include <memory>

class sphere : public hittable
{
public:
    sphere(const point3& center, double radius, std::shared_ptr<material> mat)
        : center(center), radius(std::fmax(0.0, radius)), mat(mat) {}

    bool hit(const ray& r, interval ray_t, hit_record& rec) const override
    {
        // Optimized ray-sphere quadratic intersection:
        //   ||P(t) - C||² = r²  →  a·t² - 2h·t + c = 0
        //   Δ = h² - a·c,  t = (h ± √Δ) / a
        vec3 oc = center - r.origin();
        auto a  = r.direction().length_squared();
        auto h  = dot(r.direction(), oc);
        auto c  = oc.length_squared() - radius * radius;
        auto discriminant = h * h - a * c;

        if (discriminant < 0) return false;

        auto sqrtd = std::sqrt(discriminant);

        // Find the nearest root in [t_min, t_max]
        auto root = (h - sqrtd) / a;
        if (!ray_t.surrounds(root)) {
            root = (h + sqrtd) / a;
            if (!ray_t.surrounds(root))
                return false;
        }

        rec.t  = root;
        rec.p  = r.at(rec.t);
        rec.set_face_normal(r, (rec.p - center) / radius);
        rec.mat = mat;

        return true;
    }

private:
    point3                    center;
    double                    radius;
    std::shared_ptr<material> mat;
};

#endif // SPHERE_H
