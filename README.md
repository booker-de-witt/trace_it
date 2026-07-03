# TRACE_IT - Photorealistic C++ Ray Tracer

A custom-built photorealistic ray tracer / path tracer written from scratch in C++. It renders a 250-frame animated scene at 1080p via recursive path tracing, multi-sample anti-aliasing, and a high-performance multithreaded CPU rendering pipeline.

---

## Features

### Recursive Path Tracing
- 40-bounce recursive ray tracing: each ray scatters, reflects, or refracts up to 40 times before termination.
- Physically based light transport: illumination emerges naturally from material interactions and the sky gradient, with no hard-coded light sources.
- Energy accumulates recursively: `color = attenuation x ray_color(scattered, depth-1)`.

### Multi-Sample Anti-Aliasing (MSAA)
- 100 stratified random samples per pixel, each firing a ray with a sub-pixel jitter offset (`sample_square()`).
- Sample contributions are averaged to produce smooth edges, accurate soft shadows, and reduced noise.

### Custom 3D Vector Mathematics (`vec3.h`)
- Hand-rolled `vec3` class with full operator overloading (`+`, `-`, `*`, `/`, `[]`).
- Geometric utilities: `dot`, `cross`, `unit_vector`, `length`, `length_squared`.
- Sampling utilities: `random_unit_vector`, `random_on_hemisphere`.
- Physics utilities: `reflect` (specular), `refract` (Snell's law).

### Multithreaded CPU Rendering Pipeline (`camera.h`)
- Detects CPU cores via `std::thread::hardware_concurrency()` (or a user-supplied `--threads` value).
- Interleaved row distribution: thread T processes rows T, T+N, T+2N, and so on. This provides better load balancing than contiguous bands because all threads finish at approximately the same time regardless of scene complexity.
- Uses a flat `vector<color>` pixel buffer (row-major) for better cache locality than 2D vectors.
- Thread-local `std::mt19937` PRNG (`thread_local` in `rtweekend.h`): each thread has its own independently seeded Mersenne Twister generator, eliminating the global mutex that `std::rand()` requires. This is the single largest performance improvement in the pipeline.
- Progress is tracked with `std::atomic<int>` (lock-free); only the `clog` stream uses a lightweight `std::mutex`.
- All threads are joined before PPM output is written, guaranteeing correct scanline order.

### Material System (`material.h`)

| Material | Description |
|---|---|
| Lambertian | Diffuse scattering via random unit vector plus surface normal (cosine-weighted). |
| Metal | Specular reflection with configurable `fuzz` for brushed or glossy finishes. |
| Dielectric | Glass via Snell's law refraction and Schlick's approximation at grazing angles. |

### Ray-Sphere Intersection (`sphere.h`)
- Optimized quadratic formula: `delta = h^2 - a*c` (avoids a factor-of-4 waste).
- Selects the nearest valid root within `[t_min, t_max]`.
- Front-face normal detection for correct inside/outside rendering.

### Animated 250-Frame Sequence (`main.cpp`)
- Camera orbits 360 degrees over 250 frames: `lookfrom = (5*sin(theta), 2, 5*cos(theta))`.
- Dynamic zoom-in / zoom-out: `vfov = 40 + 20*sin(theta)`.
- Frames are output as `frames/frame001.ppm` through `frames/frame250.ppm`.
- Frames can optionally be assembled into `output.mp4` via ffmpeg.

---

## Build and Run

### Prerequisites
- C++17-compatible compiler (GCC 9+, Clang 10+, or MSVC 2019+)
- `ffmpeg` (optional, required only for video assembly)

### Compile

```bash
# Configure and build using CMake
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j
```

### Run

```bash
./tracer [options]
```

---

## Command-Line Arguments

```
TRACE_IT - Photorealistic C++ Ray Tracer
=========================================

Usage:
  ./tracer [options]

Options:
  --width   N      Output image width in pixels  (default: 1920)
  --samples N      MSAA samples per pixel         (default: 100)
  --depth   N      Max path-trace ray bounces     (default: 40)
  --frames  N      Total animation frames         (default: 250)
  --threads N      Worker thread count (0=auto)   (default: 0)
  --no-video       Skip ffmpeg video assembly
  --help / -h      Show this help message
```

### Examples

```bash
# Full 1080p, 250 frames (default)
./tracer

# Quick preview render
./tracer --width 640 --frames 10 --samples 10

# High-quality render
./tracer --samples 500 --depth 50

# Pin to 8 threads, skip video
./tracer --threads 8 --no-video

# 4K render
./tracer --width 3840
```

---

## Architecture

```text
Video Render/
├── CMakeLists.txt      CMake build configuration
├── src/
│   └── main.cpp         CLI parsing, scene setup, animation loop, file I/O
├── include/
│   ├── camera.h          Multithreaded render pipeline, path tracing, MSAA
│   ├── vec3.h             Custom 3D vector math library
│   ├── ray.h               Ray abstraction (origin + direction)
│   ├── hittable.h           Abstract hittable interface + hit_record
│   ├── hittable_list.h       Scene container (list of hittables)
│   ├── sphere.h                Ray-sphere quadratic intersection
│   ├── material.h                Lambertian, Metal, Dielectric materials
│   ├── color.h                     Gamma correction + PPM pixel output
│   ├── interval.h                    Numeric interval utility [min, max]
│   └── rtweekend.h                     Constants, thread_local PRNG, common includes
└── frames/               Output directory for per-frame PPM images
```

---

## Multithreading Design

```
Image rows: 0 --------------------------------- 1079
            |     |     |     |     |
         T0    T1    T2    T3  ... TN   (N = hardware cores)
         0,N  1,N+1 2,N+2 3,N+3       (interleaved, not contiguous)
            |     |     |     |     |
            +-----+-----+-----+-----+
                  join() -> write PPM
```

Key design decisions:

| Decision | Rationale |
|---|---|
| Interleaved rows (`j += N`) | Even load balancing; threads finish together. |
| Flat `vector<color>` buffer | Row-major layout, better CPU cache utilization. |
| `thread_local std::mt19937` | Each thread has an independent PRNG; no global lock. |
| Write after `join()` | Correct scanline order without any output locking. |
| `std::atomic` progress counter | Lock-free scanline counting. |

---

## Physics and Math Notes

Ray-sphere intersection (optimized quadratic):

```
||P(t) - C||^2 = r^2  ->  a*t^2 - 2h*t + c = 0
delta = h^2 - a*c,  t = (h +/- sqrt(delta)) / a
```

Snell's Law (dielectric refraction):

```
eta1 * sin(theta1) = eta2 * sin(theta2)
```

Schlick's Approximation (reflectance at grazing angles):

```
R(theta) = R0 + (1 - R0)(1 - cos(theta))^5
R0 = ((eta1 - eta2) / (eta1 + eta2))^2
```

---

## Default Configuration

| Parameter | Value | Description |
|---|---|---|
| `image_width` | 1920 | 1080p (16:9 -> 1920x1080) |
| `samples_per_pixel` | 100 | MSAA samples per pixel |
| `max_depth` | 40 | Path-trace bounce limit |
| `total_frames` | 250 | Animation frame count |
| Threads | Auto | `hardware_concurrency()` |
| Output format | PPM -> MP4 | Via ffmpeg |

---

## Output

- Format: PPM (Portable Pixmap), no external image library required.
- Resolution: 1920 x 1080 (Full HD / 1080p) by default.
- Gamma correction: square-root approximation (gamma 2.0).
- Video: `output.mp4` assembled via ffmpeg at 25 fps.

---

## Acknowledgements

Inspired by "Ray Tracing in One Weekend" by Peter Shirley (https://raytracing.github.io/). All rendering code, multithreading architecture, material system, and animation loop were written from scratch.
