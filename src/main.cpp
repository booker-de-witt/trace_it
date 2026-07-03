#include "rtweekend.h"
#include "hittable_list.h"
#include "sphere.h"
#include "camera.h"
#include "material.h"

#include <fstream>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/stat.h>

// ---------------------------------------------------------------------------
// Render settings — populated from CLI, then forwarded to camera
// ---------------------------------------------------------------------------
struct render_settings
{
    double aspect_ratio      = 16.0 / 9.0;
    int    image_width       = 1920;   // 1080p default
    int    samples_per_pixel = 100;    // MSAA samples per pixel
    int    max_depth         = 40;     // Path-trace bounce limit
    int    total_frames      = 250;    // Animation length in frames
    int    threads           = 0;      // 0 = auto (hardware_concurrency)
    bool   make_video        = true;   // Auto-assemble frames with ffmpeg
};

// ---------------------------------------------------------------------------
// CLI help / usage
// ---------------------------------------------------------------------------
static void print_usage(const char* program)
{
    std::cerr
        << "\nTRACE_IT — Photorealistic C++ Ray Tracer\n"
        << "==========================================\n\n"
        << "Usage:\n"
        << "  " << program << " [options]\n\n"
        << "Options:\n"
        << "  --width   N      Image width in pixels         (default: 1920)\n"
        << "  --samples N      MSAA samples per pixel         (default: 100)\n"
        << "  --depth   N      Max path-trace bounces          (default: 40)\n"
        << "  --frames  N      Total animation frames          (default: 250)\n"
        << "  --threads N      Worker threads  (0 = auto)      (default: 0)\n"
        << "  --no-video       Skip ffmpeg video assembly\n"
        << "  --help / -h      Show this help\n\n"
        << "Examples:\n"
        << "  " << program << "                              # full 1080p, 250 frames\n"
        << "  " << program << " --width 640 --frames 10     # quick preview\n"
        << "  " << program << " --samples 500 --depth 50    # high-quality\n"
        << "  " << program << " --threads 8 --no-video      # fixed threads, frames only\n\n";
}

// ---------------------------------------------------------------------------
// Argument parser — returns false on error
// ---------------------------------------------------------------------------
static bool parse_args(int argc, char** argv, render_settings& s)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        // Consume the next token as a value, or fail with a message.
        auto require_value = [&](const char* flag) -> const char*
        {
            if (i + 1 >= argc) {
                std::cerr << "ERROR: missing value for " << flag << '\n';
                return nullptr;
            }
            return argv[++i];
        };

        if (arg == "--width") {
            const char* v = require_value("--width");
            if (!v) return false;
            s.image_width = std::atoi(v);
            if (s.image_width <= 0) {
                std::cerr << "ERROR: --width must be > 0\n";
                return false;
            }
        }
        else if (arg == "--samples") {
            const char* v = require_value("--samples");
            if (!v) return false;
            s.samples_per_pixel = std::atoi(v);
            if (s.samples_per_pixel <= 0) {
                std::cerr << "ERROR: --samples must be > 0\n";
                return false;
            }
        }
        else if (arg == "--depth") {
            const char* v = require_value("--depth");
            if (!v) return false;
            s.max_depth = std::atoi(v);
            if (s.max_depth <= 0) {
                std::cerr << "ERROR: --depth must be > 0\n";
                return false;
            }
        }
        else if (arg == "--frames") {
            const char* v = require_value("--frames");
            if (!v) return false;
            s.total_frames = std::atoi(v);
            if (s.total_frames <= 0) {
                std::cerr << "ERROR: --frames must be > 0\n";
                return false;
            }
        }
        else if (arg == "--threads") {
            const char* v = require_value("--threads");
            if (!v) return false;
            s.threads = std::atoi(v);
            if (s.threads < 0) {
                std::cerr << "ERROR: --threads must be >= 0 (0 = auto)\n";
                return false;
            }
        }
        else if (arg == "--no-video") {
            s.make_video = false;
        }
        else if (arg == "--help" || arg == "-h") {
            print_usage(argv[0]);
            std::exit(0);
        }
        else {
            std::cerr << "ERROR: unknown option '" << arg << "'\n";
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Make sure frames/ output directory exists
// ---------------------------------------------------------------------------
static void ensure_frames_dir()
{
    struct stat info;
    if (stat("frames", &info) != 0 || !(info.st_mode & S_IFDIR)) {
#ifdef _WIN32
        system("mkdir frames 2> nul");
#else
        system("mkdir -p frames");
#endif
    }
}

// ---------------------------------------------------------------------------
// Scene — 12 spheres with Lambertian, Metal, and Dielectric materials
// ---------------------------------------------------------------------------
static hittable_list build_scene()
{
    hittable_list world;

    // Ground plane
    world.add(make_shared<sphere>(
        point3(0.0, -100.5, -1.0), 100.0,
        make_shared<lambertian>(color(0.8, 0.8, 0.0))));

    // Main trio
    world.add(make_shared<sphere>(
        point3( 0.0, 0.0, -1.2), 0.5,
        make_shared<dielectric>(1.00 / 1.33)));

    world.add(make_shared<sphere>(
        point3(-1.0, 0.0, -1.0), 0.4,
        make_shared<lambertian>(color(0.1, 0.2, 0.5))));

    world.add(make_shared<sphere>(
        point3( 1.0, 0.0, -1.0), 0.4,
        make_shared<metal>(color(0.8, 0.6, 0.2), 0.0)));

    // Accent mini-spheres
    const struct { point3 pos; double r; std::shared_ptr<material> mat; }
    minis[] = {
        {{ 2.0, 0.0, -0.5}, 0.2, make_shared<metal>(color(1.0, 0.0, 0.0),  0.5)},
        {{-1.7, 0.0,  0.0}, 0.2, make_shared<metal>(color(1.0, 0.6, 0.0),  0.5)},
        {{ 1.0, 0.0, -2.2}, 0.2, make_shared<dielectric>(1.00 / 1.33)},
        {{-1.0, 0.0,  0.6}, 0.2, make_shared<dielectric>(1.00 / 1.50)},
        {{ 0.0, 0.0, -2.2}, 0.2, make_shared<lambertian>(color(0.0, 0.95, 1.0))},
        {{ 0.0, 0.0,  0.6}, 0.2, make_shared<lambertian>(color(0.0, 0.25, 1.0))},
        {{ 1.4, 0.0,  0.5}, 0.2, make_shared<metal>(color(1.0, 0.0, 0.85), 1.0)},
        {{-1.7, 0.0, -0.8}, 0.2, make_shared<lambertian>(color(1.0, 0.65, 0.95))},
    };
    for (const auto& m : minis)
        world.add(make_shared<sphere>(m.pos, m.r, m.mat));

    return world;
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------
int main(int argc, char** argv)
{
    render_settings settings;
    if (!parse_args(argc, argv, settings)) {
        print_usage(argv[0]);
        return 1;
    }

    const int image_height =
        static_cast<int>(settings.image_width / settings.aspect_ratio);

    std::cerr
        << "\nTRACE_IT — starting render\n"
        << "----------------------------\n"
        << "  Resolution : " << settings.image_width << " x " << image_height << " (16:9)\n"
        << "  Samples    : " << settings.samples_per_pixel << " per pixel (MSAA)\n"
        << "  Depth      : " << settings.max_depth << " bounces\n"
        << "  Frames     : " << settings.total_frames << "\n"
        << "  Threads    : "
        << (settings.threads == 0 ? "auto" : std::to_string(settings.threads)) << "\n"
        << "  Video      : " << (settings.make_video ? "yes (ffmpeg)" : "no") << "\n\n";

    ensure_frames_dir();

    auto  world = build_scene();
    camera cam;
    cam.aspect_ratio        = settings.aspect_ratio;
    cam.image_width         = settings.image_width;
    cam.samples_per_pixel   = settings.samples_per_pixel;
    cam.max_depth           = settings.max_depth;
    cam.num_threads_override = settings.threads;
    cam.vup                 = vec3(0, 1, 0);

    for (int i = 1; i <= settings.total_frames; i++)
    {
        char filename[64];
        std::sprintf(filename, "frames/frame%03d.ppm", i);
        std::ofstream ppmfile(filename);

        // Orbit camera 360° over total_frames frames
        double theta = ((i - 1) * degrees_to_radians(360.0)) / settings.total_frames;
        cam.lookfrom = point3(5.0 * std::sin(theta), 2.0, 5.0 * std::cos(theta));
        cam.lookat   = point3(0, 0, -1);
        cam.vfov     = 40.0 + 20.0 * std::sin(theta); // zoom-in/out effect

        cam.render(world, ppmfile, i);
        ppmfile.close();
    }

    std::cerr << "\nAll " << settings.total_frames << " frames rendered.\n";

    if (settings.make_video) {
        std::cerr << "Assembling video with ffmpeg...\n";
        system("ffmpeg -framerate 25 -i frames/frame%03d.ppm "
               "-vf \"scale=trunc(iw/2)*2:trunc(ih/2)*2\" "
               "-c:v libx264 -pix_fmt yuv420p output.mp4 -y");
        std::cerr << "Done! Video saved as output.mp4\n";
    }

    return 0;
}
