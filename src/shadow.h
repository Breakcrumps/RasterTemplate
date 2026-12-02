#ifndef SHADOW_H
#define SHADOW_H

#include "vectors.h"
#include "uniforms.h"

struct mat4x4;
struct terrain;
struct scene;

void draw_tri_shadow(
  float *restrict shadow_map, int w, int h,
  Vec3 p0, Vec3 p1, Vec3 p2
);

void build_static_shadow_map(
  float *restrict shadow_map, int w, int h,
  const struct scene *restrict scene, const struct terrain *restrict terrain,
  struct mat4x4 light_vp, Vec3 terrain_center
);

void save_shadow_map_png(const float *shadow_map, int w, int h, const char *filename);

static inline float sample_shadow(const Uniforms *uni, Vec3 light_ndc, float ndotl)
{
  if (!uni->shadows_enabled || !uni->shadow_map || ndotl <= 0.f)
    return 1.f;

  float u = light_ndc.x * .5f + .5f;
  float v = light_ndc.y * .5f + .5f;
  float z = light_ndc.z;

  if (u < 0.f || u > 1.f || v < 0.f || v > 1.f || z < -1.f || z > 1.f)
    return 1.f;

  int sx = (int)(u * uni->sm_w);
  int sy = (int)(v * uni->sm_h);
  if (sx >= uni->sm_w)
    sx = uni->sm_w - 1;
  if (sy >= uni->sm_h)
    sy = uni->sm_h - 1;

  float bias = fmaxf(.008f * (1.f - ndotl), .0012f);
  float closest_z = uni->shadow_map[(size_t)sy * uni->sm_w + sx];

  return (z - bias > closest_z) ? 0.f : 1.f;
}

#endif
