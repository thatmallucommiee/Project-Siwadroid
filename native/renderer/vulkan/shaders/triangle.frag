#version 450
layout(set = 0, binding = 0) uniform sampler2D surfaceTexture;
layout(location = 0) in vec3 vertexColor;
layout(location = 1) in vec2 textureUV;
layout(location = 0) out vec4 outColor;
void main() {
    vec4 texel = texture(surfaceTexture, textureUV);
    outColor = vec4(texel.rgb * vertexColor, texel.a);
}
