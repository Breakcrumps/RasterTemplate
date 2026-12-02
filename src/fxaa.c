#include "fxaa.h"
#include <math.h>
#include <stdbool.h>

#define FXAA_EDGE_THRESHOLD .125f
#define FXAA_EDGE_THRESHOLD_MIN .0312f
#define FXAA_SUBPIX_TRIM .25f
#define FXAA_SUBPIX_TRIM_SCALE (1.f / (1.f - FXAA_SUBPIX_TRIM))
#define FXAA_SUBPIX_CAP .75f
#define FXAA_SEARCH_STEPS 10

void fxaa_apply(
    uint8_t *restrict dst, const uint8_t *restrict src,
    float *restrict luma_buf, int w, int h
)
{
    if (w < 3 || h < 3)
    {
        memcpy(dst, src, (size_t)w * h << 2);
        return;
    }

    const size_t total = (size_t)w * h;
    const float inv255 = 1.f / 255.f;
    int i;
    const uint32_t *restrict p32 = src; 
    for (i = 0; i < total; i++)
    {
        uint32_t c = p32[i];
        float r = c & 0xFFu;
        float g = (c >> 8) & 0xFFu;
        float b = (c >> 16) & 0xFFu;
        luma_buf[i] = (.299f * r + .587f * g + .114f * b) * inv255;
    }

    memcpy(dst, src, (size_t)w << 2);
    memcpy(&dst[(size_t)(h - 1) * w << 2], &src[(size_t)(h - 1) * w << 2], (size_t)w << 2);

    int y;
    #pragma omp parallel for schedule(dynamic, 16)
    for (y = 1; y < h - 1; y++)
    {
        size_t row = (size_t)y * w;
        memcpy(&dst[row << 2], &src[row << 2], 4);
        memcpy(&dst[(row + w - 1) << 2], &src[(row + w - 1) << 2], 4);

        for (int x = 1; x < w - 1; x++)
        {
            size_t idx = row + x;
            float lumaM = luma_buf[idx];
            float lumaN = luma_buf[idx + w];
            float lumaS = luma_buf[idx - w];
            float lumaE = luma_buf[idx + 1];
            float lumaW = luma_buf[idx - 1];

            float rangeMin = fminf(lumaM, fminf(fminf(lumaN, lumaS), fminf(lumaE, lumaW)));
            float rangeMax = fmaxf(lumaM, fmaxf(fmaxf(lumaN, lumaS), fmaxf(lumaE, lumaW)));
            float range = rangeMax - rangeMin;

            if (range < fmaxf(FXAA_EDGE_THRESHOLD_MIN, rangeMax * FXAA_EDGE_THRESHOLD))
            {
                memcpy(&dst[idx << 2], &src[idx << 2], 4);
                continue;
            }

            float lumaNW = luma_buf[idx + w - 1];
            float lumaNE = luma_buf[idx + w + 1];
            float lumaSW = luma_buf[idx - w - 1];
            float lumaSE = luma_buf[idx - w + 1];

            float lumaL = (lumaN + lumaS + lumaE + lumaW) * .25f;
            float rangeL = fabsf(lumaL - lumaM);
            float blendL = fmaxf(0.f, (rangeL / range) - FXAA_SUBPIX_TRIM) * FXAA_SUBPIX_TRIM_SCALE;
            blendL = fminf(FXAA_SUBPIX_CAP, blendL);

            float edgeVert = fabsf(.25f * lumaNW - .5f * lumaN + .25f * lumaNE)
                + fabsf(.5f * lumaW  - 1.f * lumaM + .5f * lumaE)
                + fabsf(.25f * lumaSW - .5f * lumaS + .25f * lumaSE);
            float edgeHorz = fabsf(.25f * lumaNW - .5f * lumaW + .25f * lumaSW)
                + fabsf(.5f * lumaN  - 1.f * lumaM + .5f * lumaS)
                + fabsf(.25f * lumaNE - .5f * lumaE + .25f * lumaSE);

            bool horzSpan = edgeHorz >= edgeVert;

            float luma1 = horzSpan ? lumaS : lumaW;
            float luma2 = horzSpan ? lumaN : lumaE;
            float gradient1 = fabsf(luma1 - lumaM);
            float gradient2 = fabsf(luma2 - lumaM);

            int stepNormal = (gradient1 >= gradient2) ? -1 : 1;
            float gradientScaled = .25f * fmaxf(gradient1, gradient2);
            float lumaLocalAvg = .5f * ((gradient1 >= gradient2 ? luma1 : luma2) + lumaM);

            int stepTangent = horzSpan ? 1 : w;
            int normalOffset = horzSpan ? (stepNormal * w) : stepNormal;

            int posP = (int)idx + stepTangent;
            int posN = (int)idx - stepTangent;
            int maxIdx = (int)total - 1;

            float lumaEndP = 0.f, lumaEndN = 0.f;
            bool doneP = false, doneN = false;

            for (int i = 0; i < FXAA_SEARCH_STEPS; i++)
            {
                if (!doneP)
                {
                    int p0 = posP < 0 ? 0 : (posP > maxIdx ? maxIdx : posP);
                    int p1 = p0 + normalOffset;
                    p1 = p1 < 0 ? 0 : (p1 > maxIdx ? maxIdx : p1);
                    lumaEndP = .5f * (luma_buf[p0] + luma_buf[p1]) - lumaLocalAvg;
                    doneP = fabsf(lumaEndP) >= gradientScaled;
                    if (!doneP)
                        posP += stepTangent;
                }
                if (!doneN)
                {
                    int n0 = posN < 0 ? 0 : (posN > maxIdx ? maxIdx : posN);
                    int n1 = n0 + normalOffset;
                    n1 = n1 < 0 ? 0 : (n1 > maxIdx ? maxIdx : n1);
                    lumaEndN = .5f * (luma_buf[n0] + luma_buf[n1]) - lumaLocalAvg;
                    doneN = fabsf(lumaEndN) >= gradientScaled;
                    if (!doneN)
                        posN -= stepTangent;
                }
                if (doneP && doneN)
                    break;
            }

            float dstP = (float)abs(posP - idx) / stepTangent;
            float dstN = (float)abs(idx - posN) / stepTangent;
            bool directionN = dstN < dstP;
            float dstMin = directionN ? dstN : dstP;
            float lumaEndMin = directionN ? lumaEndN : lumaEndP;

            if (((lumaM - lumaLocalAvg) < 0.f) == (lumaEndMin < 0.f))
                dstMin = .5f * (dstP + dstN);

            float spanLength = dstP + dstN;
            float pixelOffset = (-dstMin / spanLength) + .5f;
            if (pixelOffset < 0.f)
                pixelOffset = 0.f;

            float finalBlend = fmaxf(pixelOffset, blendL);

            size_t neighborIdx = (size_t)((int)idx + normalOffset);
            const uint8_t *c0 = &src[idx << 2];
            const uint8_t *c1 = &src[neighborIdx << 2];
            uint8_t *out = &dst[idx << 2];

            float invBlend = 1.f - finalBlend;
            out[0] = (uint8_t)(c0[0] * invBlend + c1[0] * finalBlend + .5f);
            out[1] = (uint8_t)(c0[1] * invBlend + c1[1] * finalBlend + .5f);
            out[2] = (uint8_t)(c0[2] * invBlend + c1[2] * finalBlend + .5f);
            out[3] = 255;
        }
    }
}
