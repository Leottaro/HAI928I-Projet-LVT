#version 460 core

layout(location = 0, binding = 0) uniform sampler2DArray output_texture;

uniform uint temporal_filter_size;
uniform uint frame_count;
uniform uint texture_i;

in vec2 f_uv;
out vec4 out_color;

// TODO: https://alain.xyz/blog/ray-tracing-filtering
void main() {
    out_color = vec4(0.);
    for (uint i = 0; i < temporal_filter_size; i++) {
        out_color += texture(output_texture, vec3(f_uv, i));
    }
    out_color /= float(temporal_filter_size);
}