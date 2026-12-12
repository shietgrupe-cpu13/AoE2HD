#include "aoe2hd/graphics/d3dx9_math.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>

static int close_to(float actual, float expected) {
    return fabsf(actual - expected) < 1.0e-5f;
}

int main(void) {
    float translation[16], inverse[16], product[16], determinant = 0.0f;
    aoe2hd_d3dx_matrix_translation(translation, 3.0f, -4.0f, 7.0f);
    assert(translation[0] == 1.0f && translation[5] == 1.0f);
    assert(translation[10] == 1.0f && translation[15] == 1.0f);
    assert(translation[12] == 3.0f && translation[13] == -4.0f);
    assert(translation[14] == 7.0f);
    assert(aoe2hd_d3dx_matrix_inverse(inverse, &determinant, translation));
    assert(close_to(determinant, 1.0f));
    assert(close_to(inverse[12], -3.0f) && close_to(inverse[13], 4.0f));
    assert(close_to(inverse[14], -7.0f));
    aoe2hd_d3dx_matrix_multiply(product, translation, inverse);
    for (unsigned i = 0; i < 16; ++i)
        assert(close_to(product[i], i % 5 == 0 ? 1.0f : 0.0f));
    aoe2hd_d3dx_matrix_multiply(translation, translation, inverse);
    for (unsigned i = 0; i < 16; ++i)
        assert(close_to(translation[i], i % 5 == 0 ? 1.0f : 0.0f));

    float rotation[16];
    aoe2hd_d3dx_matrix_rotation_yaw_pitch_roll(rotation, 0.0f, 0.0f, 0.0f);
    for (unsigned i = 0; i < 16; ++i)
        assert(close_to(rotation[i], i % 5 == 0 ? 1.0f : 0.0f));
    aoe2hd_d3dx_matrix_rotation_yaw_pitch_roll(
        rotation, 1.57079632679f, 0.0f, 0.0f);
    assert(close_to(rotation[0], 0.0f) && close_to(rotation[2], -1.0f));
    assert(close_to(rotation[8], 1.0f) && close_to(rotation[10], 0.0f));
    {
        const float yaw = 0.37f, pitch = -0.61f, roll = 0.24f;
        const float cy = cosf(yaw), sy = sinf(yaw);
        const float cp = cosf(pitch), sp = sinf(pitch);
        const float cr = cosf(roll), sr = sinf(roll);
        const float expected[16] = {
            sr * sp * sy + cr * cy, sr * cp, sr * sp * cy - cr * sy, 0,
            cr * sp * sy - sr * cy, cr * cp, cr * sp * cy + sr * sy, 0,
            cp * sy, -sp, cp * cy, 0,
            0, 0, 0, 1
        };
        aoe2hd_d3dx_matrix_rotation_yaw_pitch_roll(rotation, yaw, pitch, roll);
        for (unsigned i = 0; i < 16; ++i)
            assert(close_to(rotation[i], expected[i]));
    }

    float ortho[16];
    aoe2hd_d3dx_matrix_ortho_lh(ortho, 100.0f, 50.0f, 1.0f, 101.0f);
    assert(close_to(ortho[0], 0.02f) && close_to(ortho[5], 0.04f));
    assert(close_to(ortho[10], 0.01f) && close_to(ortho[14], -0.01f));
    assert(ortho[15] == 1.0f);

    const float vector[3] = {3.0f, 4.0f, 0.0f};
    float normalized[3];
    aoe2hd_d3dx_vec3_normalize(normalized, vector);
    assert(close_to(normalized[0], 0.6f) && close_to(normalized[1], 0.8f));
    float aliased_vector[3] = {3.0f, 4.0f, 0.0f};
    aoe2hd_d3dx_vec3_normalize(aliased_vector, aliased_vector);
    assert(close_to(aliased_vector[0], 0.6f) && close_to(aliased_vector[1], 0.8f));
    const float zero[3] = {0.0f, 0.0f, 0.0f};
    aoe2hd_d3dx_vec3_normalize(normalized, zero);
    assert(normalized[0] == 0.0f && normalized[1] == 0.0f && normalized[2] == 0.0f);

    float singular[16] = {0};
    assert(!aoe2hd_d3dx_matrix_inverse(inverse, &determinant, singular));
    assert(determinant == 0.0f);
    puts("D3DX matrix and vector fixtures passed");
    return 0;
}
