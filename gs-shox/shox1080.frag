// SPDX-FileCopyrightText: 2024 Arntzen Software AS
// SPDX-FileContributor: Hans-Kristian Arntzen
// SPDX-FileContributor: Runar Heyer
// SPDX-License-Identifier: LGPL-3.0+

#version 450
#extension GL_GOOGLE_include_directive : require

#extension GL_EXT_shader_16bit_storage : require
#extension GL_EXT_samplerless_texture_functions : require
#include "data_structures.h"
#include "swizzle_utils.h"
#include "utils.h"

layout(location = 0) out vec4 FragColor;

#if PROMOTED
layout(set = 0, binding = 0) uniform texture2DArray uPromoted;
#else
layout(set = 0, binding = 0) readonly buffer VRAM32
{
    uint data[];
} vram32;

layout(set = 0, binding = 0) readonly buffer VRAM16
{
    uint16_t data[];
} vram16;
#endif

layout(push_constant) uniform Registers
{
    uint fbp;
    uint fbw;
    uint dbx;
    uint dby;
    uint phase;
    uint phase_stride;
    uint source_width;
    uint source_height;
} registers;

layout(constant_id = 0) const int PSM = 0;
layout(constant_id = 1) const uint VRAM_MASK = 4 * 1024 * 1024 - 1;
layout(constant_id = 2) const uint SUPER_SAMPLES = 1;

const bool is_tex_16bit = PSM == PSMCT16 || PSM == PSMCT16S || PSM == PSMZ16 || PSM == PSMZ16S;

#if PROMOTED
vec4 sample_vram(uvec2 coord, uint slice)
{
    return texelFetch(uPromoted, ivec3(coord, slice), 0);
}
#else
vec4 sample_vram(uint addr, uint slice)
{
    uint payload;

    if (is_tex_16bit)
    {
        payload = rgba16_to_rgba32(uint(vram16.data[addr + slice * (VRAM_MASK + 1) / 2]), 0, 0x0, 0xff);
    }
    else
    {
        payload = vram32.data[addr + slice * (VRAM_MASK + 1) / 4];
        if (PSM != PSMCT32)
        {
            payload &= ~0xff000000u;
            payload |= 0x80000000u;
        }
    }

    return unpackUnorm4x8(payload);
}
#endif

#if PROMOTED
bool super_sample_is_valid(uvec2 coord) { return true; }
#else
bool super_sample_is_valid(uint addr)
{
    bool is_valid;

    if (is_tex_16bit)
    {
        is_valid = uint(vram16.data[addr + (VRAM_MASK + 1) / 2]) == 0xffff;
    }
    else
    {
        uint payload = vram32.data[addr + (VRAM_MASK + 1) / 4];
        if (PSM != PSMCT32)
            is_valid = (payload & 0xffffffu) == 0xffffffu;
        else
            is_valid = payload == ~0u;
    }

    return is_valid;
}
#endif

// The 8-sample grid has alternating horizontal sample positions on successive rows.
vec4 grid_sample(ivec2 point) {
    ivec2 limit = ivec2(registers.source_width, registers.source_height) * 4 - 1;
    uvec2 pos = uvec2(clamp(point, ivec2(0), limit));
    uvec2 xy = (pos >> 2u) * uvec2(1u, registers.phase_stride) +
               uvec2(registers.dbx, registers.dby + registers.phase);
    uint address = swizzle_PS2(xy.x, xy.y, registers.fbp * PGS_BLOCKS_PER_PAGE, registers.fbw, PSM, VRAM_MASK);
    uint slice = (pos.y & 1u) | (pos.x & 2u) | ((pos.y & 2u) << 1u);
    return sample_vram(address, super_sample_is_valid(address) ? 2u + slice : 0u);
}

vec4 resolve_row(float x, int row) {
    int parity = row & 1;
    float index = (x - float(parity)) * 0.5;
    int left = 2 * int(floor(index)) + parity;
    return mix(grid_sample(ivec2(left, row)), grid_sample(ivec2(left + 2, row)), fract(index));
}

void main()
{
    vec2 native_pos = gl_FragCoord.xy * vec2(registers.source_width, registers.source_height) / vec2(1920,1080);
    if (SUPER_SAMPLES == 8u) {
        vec2 grid = native_pos * 4.0 - 0.5;
        int row = int(floor(grid.y));
        FragColor = mix(resolve_row(grid.x, row), resolve_row(grid.x, row + 1), fract(grid.y));
        return;
    }
    uvec2 single_sampled_coord = uvec2(native_pos);
    uvec2 sub = uvec2(fract(native_pos) * 4.0);
    // Is this how full-height interlace is supposed to work? :|
    uvec2 coord = single_sampled_coord * uvec2(1u, registers.phase_stride) +
        uvec2(registers.dbx, registers.dby + registers.phase);

#if PROMOTED
    #define addr coord
    const int BASE_SSAA_LAYER = 1;
#else
    uint addr = swizzle_PS2(coord.x, coord.y, registers.fbp * PGS_BLOCKS_PER_PAGE, registers.fbw, PSM, VRAM_MASK);
    const int BASE_SSAA_LAYER = 2;
#endif

    if (SUPER_SAMPLES == 1)
    {
        // SUPER_SAMPLES == 2 forces 1 path.
        FragColor = sample_vram(addr, 0);
    }
    else if (SUPER_SAMPLES >= 4)
    {
        if (super_sample_is_valid(addr))
        {
            uint slice = (sub.y & 1u) | ((sub.x & 1u) << 1u) |
                         ((sub.y & 2u) << 1u) | ((sub.x & 2u) << 2u);
            // A 1080p output pixel covers nearly two vertical samples in the 512-line race buffer.
            vec4 a = sample_vram(addr, BASE_SSAA_LAYER + slice);
            vec4 b = sample_vram(addr, BASE_SSAA_LAYER + (slice ^ 1u));
            float footprint = float(registers.source_height) * (4.0 / 1080.0);
            float weight = clamp(1.0 - 1.0 / footprint, 0.0, 0.5);
            FragColor = mix(a, b, weight);
        }
        else
            FragColor = sample_vram(addr, 0);
    }
}
