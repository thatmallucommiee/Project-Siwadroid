#version 450
layout(push_constant) uniform Animation { float angle; float aspect; } animation;
layout(location = 0) out vec3 vertexColor;

const vec3 positions[8] = vec3[8](
    vec3(-0.55,-0.55,-0.55), vec3( 0.55,-0.55,-0.55),
    vec3( 0.55, 0.55,-0.55), vec3(-0.55, 0.55,-0.55),
    vec3(-0.55,-0.55, 0.55), vec3( 0.55,-0.55, 0.55),
    vec3( 0.55, 0.55, 0.55), vec3(-0.55, 0.55, 0.55)
);
const int indices[36] = int[36](
    4,5,6, 4,6,7, 1,0,3, 1,3,2,
    0,4,7, 0,7,3, 5,1,2, 5,2,6,
    3,7,6, 3,6,2, 0,1,5, 0,5,4
);
const vec3 faceColors[6] = vec3[6](
    vec3(0.08,0.78,1.0), vec3(0.18,0.95,0.55),
    vec3(0.25,0.45,1.0), vec3(1.0,0.42,0.16),
    vec3(0.85,0.25,0.72), vec3(0.95,0.78,0.22)
);

void main() {
    int vertex = gl_VertexIndex;
    vec3 p = positions[indices[vertex]];
    float ca = cos(animation.angle);
    float sa = sin(animation.angle);
    float cb = cos(animation.angle * 0.63);
    float sb = sin(animation.angle * 0.63);
    vec3 rotated = vec3(ca*p.x + sa*p.z, p.y, -sa*p.x + ca*p.z);
    rotated = vec3(rotated.x, cb*rotated.y - sb*rotated.z, sb*rotated.y + cb*rotated.z);
    float z = rotated.z + 2.4;
    vec2 projected = vec2(rotated.x / animation.aspect, rotated.y) * (1.65 / z);
    gl_Position = vec4(projected, (z - 1.0) / 3.0, 1.0);
    vertexColor = faceColors[vertex / 6];
}
