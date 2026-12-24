#version 450
layout(location = 0) out vec3 outColor;

const vec2 positions[3] = vec2[](
    vec2(0.0, -0.62),
    vec2(0.62, 0.52),
    vec2(-0.62, 0.52)
);
const vec3 colors[3] = vec3[](
    vec3(0.95, 0.55, 0.20),
    vec3(0.98, 0.82, 0.42),
    vec3(0.30, 0.68, 0.86)
);

void main() {
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    outColor = colors[gl_VertexIndex];
}
