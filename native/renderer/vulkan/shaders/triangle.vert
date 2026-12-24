#version 450
layout(push_constant) uniform Animation { float angle; float aspect; } animation;
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inUV;
layout(location = 0) out vec3 vertexColor;
layout(location = 1) out vec2 textureUV;
void main() {
    float ca = cos(animation.angle);
    float sa = sin(animation.angle);
    float cb = cos(animation.angle * 0.63);
    float sb = sin(animation.angle * 0.63);
    vec3 rotated = vec3(ca*inPosition.x + sa*inPosition.z, inPosition.y, -sa*inPosition.x + ca*inPosition.z);
    rotated = vec3(rotated.x, cb*rotated.y - sb*rotated.z, sb*rotated.y + cb*rotated.z);
    float z = rotated.z + 2.4;
    vec2 projected = vec2(rotated.x / animation.aspect, rotated.y) * (1.65 / z);
    gl_Position = vec4(projected, (z - 1.0) / 3.0, 1.0);
    vertexColor = inColor;
    textureUV = inUV;
}
