#version 450
layout(push_constant) uniform CameraTransform { mat4 mvp; } camera;
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;
layout(location = 2) in vec2 inUV;
layout(location = 0) out vec3 vertexColor;
layout(location = 1) out vec2 textureUV;
void main() {
    gl_Position = camera.mvp * vec4(inPosition, 1.0);
    vertexColor = inColor;
    textureUV = inUV;
}
