#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "gl.h"

static COLOR framebuffer[SCREEN_WIDTH * SCREEN_HEIGHT];
static COLOR pixels[64 * 64];

struct Triangle { VERTEX a, b, c; };

static VERTEX point(int x, int y, int z, int u, int v, COLOR flags = 0)
{
    return VERTEX{(x - SCREEN_WIDTH / 2) * z, (SCREEN_HEIGHT / 2 - y - 1) * z,
                  z, u, v, flags};
}

static void quad(std::vector<Triangle> &triangles, int x, int y, int w, int h,
                 int upper_left, int upper_right, int lower_left, int lower_right,
                 COLOR flags = 0)
{
    const VERTEX a = point(x, y, upper_left, 0, 0, flags);
    const VERTEX b = point(x + w, y, upper_right, 63, 0, flags);
    const VERTEX c = point(x + w, y + h, lower_right, 63, 63, flags);
    const VERTEX d = point(x, y + h, lower_left, 0, 63, flags);
    triangles.push_back(Triangle{a, b, c});
    triangles.push_back(Triangle{c, d, a});
}

static void run(const char *name, const std::vector<Triangle> &triangles, int frames)
{
    typedef std::chrono::steady_clock Clock;
    const auto start = Clock::now();
    for(int frame = 0; frame < frames; ++frame)
    {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        for(const Triangle &t : triangles)
            nglDrawTriangle(&t.a, &t.b, &t.c, false);
    }
    const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    uint64_t hash = UINT64_C(14695981039346656037);
    unsigned covered = 0;
    for(COLOR pixel : framebuffer)
    {
        hash = (hash ^ pixel) * UINT64_C(1099511628211);
        covered += pixel != 0;
    }
    std::printf("%s %016llx %u %.5f ms/frame\n", name,
                static_cast<unsigned long long>(hash), covered, ms / frames);
}

int main(int argc, char **argv)
{
    const int frames = argc > 1 ? std::max(1, std::atoi(argv[1])) : 1000;
    nglInit();
    nglSetBuffer(framebuffer);
    nglSetNearPlane(1);
    for(unsigned i = 0; i < 64 * 64; ++i)
        pixels[i] = i % 7 ? static_cast<COLOR>(i * 73 + 1) : 0;
    const TEXTURE texture{64, 64, false, 0, pixels};
    glBindTexture(&texture);

    std::vector<Triangle> triangles;
    quad(triangles, 2, 5, 315, 228, 50, 50, 50, 50);
    run("wall", triangles, frames);

    triangles.clear();
    quad(triangles, -30, 100, 380, 150, 115, 115, 28, 28);
    run("floor", triangles, frames);

    triangles.clear();
    quad(triangles, -15, 4, 335, 230, 53, 92, 62, 100);
    run("angled", triangles, frames);

    triangles.clear();
    for(int y = 0; y < 12; ++y)
        for(int x = 0; x < 16; ++x)
        {
            const int z = 45 + ((x * 11 + y * 7) % 40);
            quad(triangles, x * 20 - 3, y * 20 - 2,
                 11 + x % 9, 10 + y % 12, z, z + x % 4, z, z + y % 5);
        }
    quad(triangles, 95, 85, 98, 120, 12, 39, 40, 43, TEXTURE_TRANSPARENT);
    run("tiles-clipped-transparent", triangles, frames);
}
