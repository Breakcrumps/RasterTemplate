#include "shadow.h"
#include "terrain.h"
#include "scenes.h"
#include "misc.h"
#include <stdlib.h>
#include <math.h>

void draw_tri_shadow(
  float *restrict shadow_map, int w, int h,
  Vec3 p0, Vec3 p1, Vec3 p2
)
{
    Vec2 s0 = { (p0.x * .5f + .5f) * w, (p0.y * .5f + .5f) * h };
    Vec2 s1 = { (p1.x * .5f + .5f) * w, (p1.y * .5f + .5f) * h };
    Vec2 s2 = { (p2.x * .5f + .5f) * w, (p2.y * .5f + .5f) * h };

    float area = edge(s0, s1, s2);
    if (fabsf(area) < 1e-6f)
        return;
    if (area < 0.f)
    {
        Vec2 ts = s1; s1 = s2; s2 = ts;
        float tz = p1.z; p1.z = p2.z; p2.z = tz;
        area = -area;
    }

    int min_x = fminf(s0.x, fminf(s1.x, s2.x));
    int max_x = fmaxf(s0.x, fmaxf(s1.x, s2.x));
    int min_y = fminf(s0.y, fminf(s1.y, s2.y));
    int max_y = fmaxf(s0.y, fmaxf(s1.y, s2.y));
    if (min_x < 0)
        min_x = 0;
    if (min_y < 0)
        min_y = 0;
    if (max_x >= w)
        max_x = w - 1;
    if (max_y >= h)
        max_y = h - 1;
    if (min_x > max_x || min_y > max_y)
        return;

    float inv_area = 1.f / area;

    for (int y = min_y; y <= max_y; y++)
    {
        for (int x = min_x; x <= max_x; x++)
        {
            Vec2 p = { x + 0.5f, y + 0.5f };
            float bu = edge(s1, s2, p) * inv_area;
            float bv = edge(s2, s0, p) * inv_area;
            float bw = edge(s0, s1, p) * inv_area;
            if (bu < 0.f || bv < 0.f || bw < 0.f)
                continue;

            float z = bu * p0.z + bv * p1.z + bw * p2.z;
            if (z < -1.f || z > 1.f)
                continue;

            size_t idx = (size_t)y * w + x;
            if (z < shadow_map[idx])
                shadow_map[idx] = z;
        }
    }
}

void build_static_shadow_map(
    float *restrict shadow_map, int w, int h,
    const Scene *restrict scene, const Terrain *restrict terrain,
    Mat4x4 light_vp, Vec3 terrain_center
)
{
    size_t count = (size_t)w * h;
    for (size_t i = 0; i < count; i++)
        shadow_map[i] = 1.f;

    for (int o = 0; o < scene->obj_count; o++)
    {
        const SceneObj *obj = &scene->objects[o];
        const Mesh *mesh = obj->mesh;
        Vec3 *lverts = malloc(mesh->vert_count * sizeof(Vec3));

        for (int inst = 0; inst < obj->instance_count; inst++)
        {
            Mat4x4 m_light = mul4x4(light_vp, obj->instances[inst]);
            for (int v = 0; v < mesh->vert_count; v++)
            {
                Vec3 p = mesh->verts[v];
                Vec4 lp = mul_m4x4_v4(m_light, make_v4(p.x, p.y, p.z, 1.f));
                lverts[v] = make_v3(lp.x, lp.y, lp.z);
            }
            for (int t = 0; t < mesh->tri_count; t++)
            {
                draw_tri_shadow(
                    shadow_map, w, h,
                    lverts[mesh->indices[3 * t]],
                    lverts[mesh->indices[3 * t + 1]],
                    lverts[mesh->indices[3 * t + 2]]
                );
            }
        }
        free(lverts);
    }

    // if (terrain && terrain->heightmap)
    // {
    //     int n = terrain->grid_n;
    //     float step = terrain->step;
    //     float half = (n >> 1) * step;
    //     float ox = roundf(terrain_center.x / step) * step - half;
    //     float oz = roundf(terrain_center.z / step) * step - half;
    //     int stride = n + 1;
    //     Vec3 *grid = malloc((size_t)stride * stride * sizeof(Vec3));

    //     for (int j = 0; j <= n; j++)
    //     {
    //         for (int i = 0; i <= n; i++)
    //         {
    //             float wx = ox + i * step;
    //             float wz = oz + j * step;
    //             float wy = terrain_surface_height(terrain, wx, wz);
    //             Vec4 lp = mul_m4x4_v4(light_vp, make_v4(wx, wy, wz, 1.f));
    //             grid[j * stride + i] = make_v3(lp.x, lp.y, lp.z);
    //         }
    //     }
    //     for (int j = 0; j < n; j++)
    //     {
    //         for (int i = 0; i < n; i++)
    //         {
    //             int i00 = j * stride + i, i10 = i00 + 1;
    //             int i01 = i00 + stride, i11 = i01 + 1;
    //             draw_tri_shadow(shadow_map, w, h, grid[i00], grid[i10], grid[i01]);
    //             draw_tri_shadow(shadow_map, w, h, grid[i10], grid[i11], grid[i01]);
    //         }
    //     }
    //     free(grid);
    // }
}

void save_shadow_map_png(const float *shadow_map, int w, int h, const char *filename)
{
    size_t n = (size_t)w * h;
    float *rgb = malloc(n * 3 * sizeof(float));
    for (size_t i = 0; i < n; i++)
    {
        float d = clamp01(1.f - (shadow_map[i] * .5f + .5f));
        rgb[i * 3] = rgb[i * 3 + 1] = rgb[i * 3 + 2] = d;
    }
    save_image_f32_png_rgb(rgb, filename, w, h, 3, 1.f);
    free(rgb);
}
