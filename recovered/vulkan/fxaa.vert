#version 450
layout(location = 0) out vec2 uv;
void main() {
    vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
    // The oversized triangle spans [-1, 3] in clip space. Its visible area is
    // p in [0, 1], so use p directly to cover the full source image.
    uv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
