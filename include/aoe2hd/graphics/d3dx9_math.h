#ifndef AOE2HD_GRAPHICS_D3DX9_MATH_H
#define AOE2HD_GRAPHICS_D3DX9_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

void aoe2hd_d3dx_matrix_translation(float out[16], float x, float y, float z);
void aoe2hd_d3dx_matrix_rotation_yaw_pitch_roll(
    float out[16], float yaw, float pitch, float roll);
void aoe2hd_d3dx_matrix_multiply(
    float out[16], const float left[16], const float right[16]);
void aoe2hd_d3dx_matrix_ortho_lh(
    float out[16], float width, float height, float z_near, float z_far);
int aoe2hd_d3dx_matrix_inverse(
    float out[16], float *determinant, const float matrix[16]);
void aoe2hd_d3dx_vec3_normalize(float out[3], const float vector[3]);

#ifdef __cplusplus
}
#endif

#endif
