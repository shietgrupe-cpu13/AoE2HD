#include "aoe2hd/graphics/d3dx9_math.h"

#include <math.h>
#include <string.h>

void aoe2hd_d3dx_matrix_translation(float out[16], float x, float y, float z) {
    static const float identity[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
    memcpy(out, identity, sizeof(identity));
    out[12] = x;
    out[13] = y;
    out[14] = z;
}

void aoe2hd_d3dx_matrix_rotation_yaw_pitch_roll(
    float out[16], float yaw, float pitch, float roll) {
    const float cy = cosf(yaw), sy = sinf(yaw);
    const float cp = cosf(pitch), sp = sinf(pitch);
    const float cr = cosf(roll), sr = sinf(roll);

    // D3DX row-major matrix layout and yaw(Y), pitch(X), roll(Z) order.
    const float result[16] = {
        cr * cy + sr * sp * sy,  sr * cp,  -cr * sy + sr * sp * cy,  0,
        -sr * cy + cr * sp * sy, cr * cp,   sr * sy + cr * sp * cy,  0,
        cp * sy,                 -sp,       cp * cy,                  0,
        0, 0, 0, 1
    };
    memcpy(out, result, sizeof(result));
}

void aoe2hd_d3dx_matrix_multiply(
    float out[16], const float left[16], const float right[16]) {
    float result[16];
    for (unsigned row = 0; row < 4; ++row) {
        for (unsigned column = 0; column < 4; ++column) {
            result[row * 4 + column] =
                left[row * 4] * right[column] +
                left[row * 4 + 1] * right[4 + column] +
                left[row * 4 + 2] * right[8 + column] +
                left[row * 4 + 3] * right[12 + column];
        }
    }
    memcpy(out, result, sizeof(result));
}

void aoe2hd_d3dx_matrix_ortho_lh(
    float out[16], float width, float height, float z_near, float z_far) {
    float result[16] = {0};
    result[0] = 2.0f / width;
    result[5] = 2.0f / height;
    result[10] = 1.0f / (z_far - z_near);
    result[14] = z_near / (z_near - z_far);
    result[15] = 1.0f;
    memcpy(out, result, sizeof(result));
}

int aoe2hd_d3dx_matrix_inverse(
    float out[16], float *determinant, const float matrix[16]) {
    double augmented[4][8];
    double det = 1.0;
    int sign = 1;

    for (unsigned row = 0; row < 4; ++row) {
        for (unsigned column = 0; column < 4; ++column) {
            const float value = matrix[row * 4 + column];
            if (!isfinite(value)) {
                if (determinant) *determinant = NAN;
                return 0;
            }
            augmented[row][column] = value;
            augmented[row][column + 4] = row == column ? 1.0 : 0.0;
        }
    }

    for (unsigned column = 0; column < 4; ++column) {
        unsigned pivot = column;
        for (unsigned row = column + 1; row < 4; ++row) {
            if (fabs(augmented[row][column]) > fabs(augmented[pivot][column]))
                pivot = row;
        }
        if (augmented[pivot][column] == 0.0) {
            if (determinant) *determinant = 0.0f;
            return 0;
        }
        if (pivot != column) {
            for (unsigned j = 0; j < 8; ++j) {
                const double swap = augmented[column][j];
                augmented[column][j] = augmented[pivot][j];
                augmented[pivot][j] = swap;
            }
            sign = -sign;
        }

        const double divisor = augmented[column][column];
        det *= divisor;
        for (unsigned j = 0; j < 8; ++j) augmented[column][j] /= divisor;
        for (unsigned row = 0; row < 4; ++row) {
            if (row == column) continue;
            const double factor = augmented[row][column];
            for (unsigned j = 0; j < 8; ++j)
                augmented[row][j] -= factor * augmented[column][j];
        }
    }

    det *= sign;
    if (!isfinite(det)) {
        if (determinant) *determinant = (float)det;
        return 0;
    }
    float result[16];
    for (unsigned row = 0; row < 4; ++row)
        for (unsigned column = 0; column < 4; ++column)
            result[row * 4 + column] = (float)augmented[row][column + 4];
    if (determinant) *determinant = (float)det;
    memcpy(out, result, sizeof(result));
    return 1;
}

void aoe2hd_d3dx_vec3_normalize(float out[3], const float vector[3]) {
    const float x = vector[0], y = vector[1], z = vector[2];
    const float length_squared = x * x + y * y + z * z;
    if (!(length_squared > 0.0f)) {
        out[0] = out[1] = out[2] = 0.0f;
        return;
    }
    const float reciprocal_length = 1.0f / sqrtf(length_squared);
    out[0] = x * reciprocal_length;
    out[1] = y * reciprocal_length;
    out[2] = z * reciprocal_length;
}
