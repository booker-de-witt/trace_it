#ifndef CAMERA_H
#define CAMERA_H

#include "material.h"
#include "hittable.h"
#include <thread>
#include <vector>
#include <mutex>
#include <atomic>

class camera
{
public:
    // -----------------------------------------------------------------------
    // Public render parameters (set before calling render())
    // -----------------------------------------------------------------------
    double aspect_ratio        = 16.0 / 9.0; // Width / height ratio
    int    image_width         = 1920;        // Output width in pixels (1080p)
    int    samples_per_pixel   = 100;         // MSAA samples per pixel
    int    max_depth           = 40;          // Max recursive path-trace bounces
    double vfov                = 90.0;        // Vertical field of view (degrees)
    int    num_threads_override = 0;          // 0 = auto via hardware_concurrency
    point3 lookfrom  = point3(0,  0, 0);      // Camera position
    point3 lookat    = point3(0,  0, -1);     // Look-at target
    vec3   vup       = vec3(0,  1, 0);        // World up vector

    // -----------------------------------------------------------------------
    // Render the scene to `out` as a PPM image stream.
    // Parallelises per-scanline work across N CPU threads.
    // -----------------------------------------------------------------------
    void render(const hittable& world, std::ostream& out, int framenum)
    {
        initialize();

        // ------------------------------------------------------------------
        // Multithreading strategy: interleaved row distribution
        //   Thread T owns rows T, T+N, T+2N, …  (N = thread count)
        //
        //   Why interleaved rather than contiguous bands?
        //   → Complex geometry tends to cluster in the centre of the frame.
        //     Interleaving spreads that work across all threads so no single
        //     thread becomes the bottleneck.
        //
        //   Thread-safety:
        //   → pixel buffer: each thread writes to its own rows — zero lock.
        //   → PRNG: thread_local mt19937 in random_double() — zero lock.
        //   → progress: std::atomic (lock-free counter).
        //   → clog output: std::mutex (write is rare, so cost is negligible).
        // ------------------------------------------------------------------
        int num_threads = num_threads_override;
        if (num_threads <= 0) {
            num_threads = static_cast<int>(std::thread::hardware_concurrency());
            if (num_threads <= 0) num_threads = 4;
        }

        // Flat row-major buffer: index = j * image_width + i
        std::vector<color> buffer(
            static_cast<size_t>(image_width) * image_height,
            color(0, 0, 0));

        std::atomic<int> scanlines_done{0};
        std::mutex       clog_mutex;

        auto worker = [&](int thread_id)
        {
            for (int j = thread_id; j < image_height; j += num_threads)
            {
                for (int i = 0; i < image_width; i++)
                {
                    color pixel_color(0, 0, 0);
                    // MSAA: average samples_per_pixel jittered ray samples
                    for (int s = 0; s < samples_per_pixel; s++)
                        pixel_color += ray_color(get_ray(i, j), max_depth, world);

                    buffer[static_cast<size_t>(j) * image_width + i] =
                        pixel_samples_scale * pixel_color;
                }

                int done = ++scanlines_done;
                if (done % 50 == 0 || done == image_height) {
                    std::lock_guard<std::mutex> lk(clog_mutex);
                    std::clog << "\rFrame " << framenum
                              << "  scanlines: " << done
                              << " / " << image_height << "   " << std::flush;
                }
            }
        };

        // Launch threads
        std::vector<std::thread> threads;
        threads.reserve(num_threads);
        for (int t = 0; t < num_threads; t++)
            threads.emplace_back(worker, t);
        for (auto& th : threads)
            th.join();

        // Write PPM: header + pixels in scanline order
        out << "P3\n" << image_width << ' ' << image_height << "\n255\n";
        for (int j = 0; j < image_height; j++)
            for (int i = 0; i < image_width; i++)
                write_color(out, buffer[static_cast<size_t>(j) * image_width + i]);

        std::clog << "\rDone Frame " << framenum
                  << "                                   \n";
    }

private:
    // -----------------------------------------------------------------------
    // Private state (populated by initialize())
    // -----------------------------------------------------------------------
    int    image_height;
    double pixel_samples_scale; // = 1 / samples_per_pixel
    point3 center;
    point3 pixel00_loc;
    vec3   pixel_delta_u;
    vec3   pixel_delta_v;
    vec3   u, v, w;             // Camera frame basis vectors

    void initialize()
    {
        image_height = static_cast<int>(image_width / aspect_ratio);
        if (image_height < 1) image_height = 1;

        pixel_samples_scale = 1.0 / samples_per_pixel;
        center = lookfrom;

        // Viewport geometry
        auto focal_length    = (lookfrom - lookat).length();
        auto theta           = degrees_to_radians(vfov);
        auto h               = std::tan(theta / 2);
        auto viewport_height = 2.0 * h * focal_length;
        auto viewport_width  = viewport_height * (static_cast<double>(image_width) / image_height);

        // Camera basis vectors (right-handed coordinate frame)
        w = unit_vector(lookfrom - lookat);
        u = unit_vector(cross(vup, w));
        v = cross(w, u);

        // Pixel grid vectors
        vec3 viewport_u = viewport_width  *  u;
        vec3 viewport_v = viewport_height * -v;
        pixel_delta_u   = viewport_u / image_width;
        pixel_delta_v   = viewport_v / image_height;

        // Upper-left pixel location
        auto upper_left = center - (focal_length * w) - viewport_u / 2 - viewport_v / 2;
        pixel00_loc = upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);
    }

    // Construct a ray with sub-pixel MSAA jitter toward pixel (i, j)
    ray get_ray(int i, int j) const
    {
        auto offset = sample_square();
        auto target = pixel00_loc
                    + ((i + offset.x()) * pixel_delta_u)
                    + ((j + offset.y()) * pixel_delta_v);
        return ray(center, target - center);
    }

    // Random offset in [-.5, .5]² for MSAA jitter
    static vec3 sample_square()
    {
        return vec3(random_double() - 0.5, random_double() - 0.5, 0);
    }

    // Recursive path tracer: traces a ray for up to `depth` bounces.
    // Uses physically-based scatter/reflect/refract from the material system.
    color ray_color(const ray& r, int depth, const hittable& world) const
    {
        if (depth <= 0)
            return color(0, 0, 0);

        hit_record rec;
        // t_min = 0.001 avoids self-intersection ("shadow acne")
        if (world.hit(r, interval(0.001, infinity), rec))
        {
            ray   scattered;
            color attenuation;
            if (rec.mat->scatter(r, rec, attenuation, scattered))
                return attenuation * ray_color(scattered, depth - 1, world);
            return color(0, 0, 0);
        }

        // Sky gradient background (white → light blue)
        vec3 unit_dir = unit_vector(r.direction());
        auto a = 0.5 * (unit_dir.y() + 1.0);
        return (1.0 - a) * color(1.0, 1.0, 1.0) + a * color(0.5, 0.7, 1.0);
    }
};

#endif // CAMERA_H
