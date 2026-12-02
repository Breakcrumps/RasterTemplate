#ifndef TERRAIN_H
#define TERRAIN_H

#include <inttypes.h>
#include "vectors.h"

struct uniforms;
struct texture;

typedef struct terrain_vert
{
    Vec4 clip;
    Vec3 n_view;
    Vec2 uv;
    Vec3 light_ndc;
    float blend;
} TerrainVert;

typedef struct terrain
{
    float *heightmap;
    int hm_w, hm_h;
    float world_size;
    float height_scale;

    int grid_n;
    float step;
    TerrainVert *cache;
} Terrain;

void terrain_init(
    Terrain *t, int grid_n, float step,
    float height_scale,
    unsigned int seed, int octaves
);
void terrain_free(Terrain *t);
void terrain_save_heightmap_png(const Terrain *t, const char *path);

float terrain_surface_height(const Terrain *t, float wx, float wz);
Vec3 terrain_sample_normal(const Terrain *t, float wx, float wz);

void terrain_draw(
    uint8_t *restrict pixels, float *restrict depth, int width, int height,
    Terrain *restrict t, Vec3 camera_pos,
    const struct uniforms *restrict uni,
    const struct texture *restrict grass, const struct texture *restrict rock
);

#endif
