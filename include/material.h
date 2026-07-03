#ifndef MATERIAL_H
#define MATERIAL_H

#include "hittable.h"

// ---------------------------------------------------------------------------
// Abstract material interface
// ---------------------------------------------------------------------------
class material
{
public:
    virtual ~material() = default;

    // Returns true if the ray scatters; writes scattered ray and attenuation.
    virtual bool scatter(
        const ray& r_in,
        const hit_record& rec,
        color& attenuation,
        ray& scattered) const
    {
        (void)r_in; (void)rec; (void)attenuation; (void)scattered;
        return false;
    }
};

// ---------------------------------------------------------------------------
// Lambertian (diffuse) — cosine-weighted scattering
// ---------------------------------------------------------------------------
class lambertian : public material
{
public:
    explicit lambertian(const color& albedo) : albedo(albedo) {}

    bool scatter(const ray& /*r_in*/, const hit_record& rec,
                 color& attenuation, ray& scattered) const override
    {
        auto scatter_direction = rec.normal + random_unit_vector();
        if (scatter_direction.near_zero())
            scatter_direction = rec.normal;  // degenerate catch
        scattered   = ray(rec.p, scatter_direction);
        attenuation = albedo;
        return true;
    }

private:
    color albedo;
};

// ---------------------------------------------------------------------------
// Metal — specular reflection with optional fuzz for brushed look
// ---------------------------------------------------------------------------
class metal : public material
{
public:
    metal(const color& albedo, double fuzz)
        : albedo(albedo), fuzz(fuzz < 1.0 ? fuzz : 1.0) {}

    bool scatter(const ray& r_in, const hit_record& rec,
                 color& attenuation, ray& scattered) const override
    {
        vec3 reflected = reflect(unit_vector(r_in.direction()), rec.normal);
        scattered   = ray(rec.p, reflected + fuzz * random_unit_vector());
        attenuation = albedo;
        return dot(scattered.direction(), rec.normal) > 0;
    }

private:
    color  albedo;
    double fuzz;
};

// ---------------------------------------------------------------------------
// Dielectric (glass) — Snell's law refraction + Schlick reflectance
// ---------------------------------------------------------------------------
class dielectric : public material
{
public:
    explicit dielectric(double refraction_index) : ir(refraction_index) {}

    bool scatter(const ray& r_in, const hit_record& rec,
                 color& attenuation, ray& scattered) const override
    {
        attenuation    = color(1.0, 1.0, 1.0);
        double ri      = rec.front_face ? (1.0 / ir) : ir;

        vec3 unit_dir  = unit_vector(r_in.direction());
        double cos_theta = std::fmin(dot(-unit_dir, rec.normal), 1.0);
        double sin_theta = std::sqrt(1.0 - cos_theta * cos_theta);

        bool cannot_refract = (ri * sin_theta) > 1.0;
        vec3 direction;

        if (cannot_refract || schlick(cos_theta, ri) > random_double())
            direction = reflect(unit_dir, rec.normal);
        else
            direction = refract(unit_dir, rec.normal, ri);

        scattered = ray(rec.p, direction);
        return true;
    }

private:
    double ir; // refractive index (relative to enclosing medium)

    // Schlick's approximation for reflectance at grazing angles
    static double schlick(double cosine, double ref_idx)
    {
        auto r0 = (1.0 - ref_idx) / (1.0 + ref_idx);
        r0 = r0 * r0;
        return r0 + (1.0 - r0) * std::pow(1.0 - cosine, 5.0);
    }
};

#endif // MATERIAL_H
