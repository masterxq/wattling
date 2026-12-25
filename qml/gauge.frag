// SPDX-License-Identifier: GPL-3.0-or-later
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float value;  // 0..1 of the scale
    float extent; // half the edge of the item in units of the design
    float pixel;  // size of a pixel in units of the design
};

const float R = 155.0;
const float HALF = 6.5;
const float SWEEP = 4.71238898; // 270 degrees
const float START = 2.35619449; // lower left

// Distance to an arc of the radius R from START over the angle a
float arc(vec2 p, float a)
{
    float t = mod(atan(p.y, p.x) - START, 6.28318531);
    if (t <= a)
        return abs(length(p) - R);
    vec2 s = R * vec2(cos(START), sin(START));
    vec2 e = R * vec2(cos(START + a), sin(START + a));
    return min(distance(p, s), distance(p, e));
}

void main()
{
    vec2 p = (qt_TexCoord0 - 0.5) * 2.0 * extent;
    float x = clamp((p.x + R) / (2.0 * R), 0.0, 1.0);
    vec3 warm = x < 0.55 ? mix(vec3(0.612, 0.788, 0.878), vec3(0.910, 0.765, 0.541), x / 0.55)
                         : mix(vec3(0.910, 0.765, 0.541), vec3(0.910, 0.514, 0.227), (x - 0.55) / 0.45);
    vec4 c = vec4(0.169, 0.192, 0.227, 1.0) * (1.0 - smoothstep(-pixel, pixel, arc(p, SWEEP) - HALF));
    float on = smoothstep(0.0, 0.01, value);
    float d = arc(p, SWEEP * value) - HALF;
    float halo = 0.6 * on * exp(-max(d, 0.0) / 10.0) * (1.0 - smoothstep(30.0, 60.0, d));
    c = vec4(warm, 1.0) * halo + c * (1.0 - halo * 0.6);
    float a = on * (1.0 - smoothstep(-pixel, pixel, d));
    c = mix(c, vec4(warm, 1.0), a);
    fragColor = vec4(c.rgb, min(c.a, 1.0)) * qt_Opacity;
}
