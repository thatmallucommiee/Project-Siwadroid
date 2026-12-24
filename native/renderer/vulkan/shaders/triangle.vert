#version 450
layout(location = 0) out vec3 vertexColor;
void main() {
    const vec2 positions[3] = vec2[3](
        vec2(0.0, -0.62),
        vec2(0.62, 0.52),
        vec2(-0.62, 0.52)
    );
    const vec3 colors[3] = vec3[3](
        vec3(0.10, 0.78, 1.00),
        vec3(0.20, 0.95, 0.62),
        vec3(0.32, 0.42, 1.00)
    );
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    vertexColor = colors[gl_VertexIndex];
}