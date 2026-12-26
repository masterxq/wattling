// SPDX-License-Identifier: GPL-3.0-or-later
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float level; // 0..1, power
    vec2 centre; // of the gauge, from the centre of the window
    vec2 size;   // in units of the design (the gauge is 412 wide)
};

float glow(vec2 p, vec2 c, vec2 r)
{
    vec2 q = (p - c) / r;
    float f = clamp(1.0 - dot(q, q), 0.0, 1.0);
    return f * f;
}

void main()
{
    vec2 p = (qt_TexCoord0 - 0.5) * size - centre;
    float l = 0.35 + 0.65 * level;
    vec3 c = vec3(0.055, 0.067, 0.094);
    c += l * 0.55 * glow(p, vec2(-107.0, 0.0), vec2(270.0, 270.0)) * vec3(0.12, 0.42, 0.35);
    c += l * 0.50 * glow(p, vec2(124.0, -19.0), vec2(260.0, 280.0)) * vec3(0.29, 0.22, 0.53);
    c += l * 0.55 * glow(p, vec2(8.0, 150.0), vec2(320.0, 270.0)) * vec3(0.54, 0.29, 0.14);
    // noise of one step against banding
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    c += (n - 0.5) / 255.0;
    fragColor = vec4(c, 1.0) * qt_Opacity;
}
