#version 460 core

layout(location = 0, binding = 0) uniform sampler2D output_texture;

in vec2 f_uv;
out vec4 out_color;

void main() {
  out_color = texture(output_texture, f_uv);
}