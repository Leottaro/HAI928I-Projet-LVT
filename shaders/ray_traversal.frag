#version 460 core

// ================================================================================================
// ======================================== IN/OUT/UNIFORMS =======================================
// ================================================================================================

uniform float near_plane;
uniform vec3 cam_pos;
uniform mat4 viewproj_inverse;
uniform vec2 inv_screen;

uniform sampler3D grid_cell_densities;
uniform uvec3 grid_size;
uniform vec3 grid_pos;
uniform vec3 grid_cell_dims;
vec3 grid_max = grid_pos + grid_size * grid_cell_dims;

uniform uint n_samples;
uniform uint display_type; // 0 = AIP, 1 = MIP, 2 = Volumetric
uniform vec3 scattering_coefs;

// TODO: multiple lights, each got a color
uniform vec3 sun_pos;

in vec2 f_uv;
out vec4 out_color;

// ================================================================================================
// ==================================== RAY GENERATION HELPERS ====================================
// ================================================================================================

// Source - https://stackoverflow.com/a/17479300
// Posted by Spatial
// Retrieved 2026-11-27, License - CC BY-SA 3.0
// A single iteration of Bob Jenkins' One-At-A-Time hashing algorithm.
uint hash( uint x ) {
    x += ( x << 10u );
    x ^= ( x >>  6u );
    x += ( x <<  3u );
    x ^= ( x >> 11u );
    x += ( x << 15u );
    return x;
}
// Compound versions of the hashing algorithm I whipped together.
uint hash( uvec2 v ) { return hash( v.x ^ hash(v.y)                         ); }
uint hash( uvec3 v ) { return hash( v.x ^ hash(v.y) ^ hash(v.z)             ); }
uint hash( uvec4 v ) { return hash( v.x ^ hash(v.y) ^ hash(v.z) ^ hash(v.w) ); }
// Construct a float with half-open range [0:1] using low 23 bits.
// All zeroes yields 0.0, all ones yields the next smallest representable value below 1.0.
float floatConstruct( uint m ) {
    const uint ieeeMantissa = 0x007FFFFFu; // binary32 mantissa bitmask
    const uint ieeeOne      = 0x3F800000u; // 1.0 in IEEE binary32

    m &= ieeeMantissa;                     // Keep only mantissa bits (fractional part)
    m |= ieeeOne;                          // Add fractional part to 1.0

    float  f = uintBitsToFloat( m );       // Range [1:2]
    return f - 1.0;                        // Range [0:1]
}
// Pseudo-random value in half-open range [0:1].
float random( float x ) { return floatConstruct(hash(floatBitsToUint(x))); }
float random( vec2  v ) { return floatConstruct(hash(floatBitsToUint(v))); }
float random( vec3  v ) { return floatConstruct(hash(floatBitsToUint(v))); }
float random( vec4  v ) { return floatConstruct(hash(floatBitsToUint(v))); }

vec2 screenToCamSpace(vec2 screen_coords) {
    return vec2((screen_coords.x - 0.5) * 2., (0.5 - screen_coords.y) * 2.);
}
vec3 applyTransformation(vec3 vec, float w, mat4 transfo) {
    vec4 temp = transfo * vec4(vec, w);
    return temp.w == 0 ? vec3(temp.x, temp.y, temp.z) : vec3(temp.x, temp.y, temp.z) / temp.w;
}
uvec3 posToCellPos(vec3 _pos) {
    vec3 rel = floor((_pos - grid_pos) / grid_cell_dims);
    return uvec3(max(rel, vec3(0.0)));
}

// ================================================================================================
// ===================================== RAY TRAVERSAL HELPERS ====================================
// ================================================================================================

const float FLT_MAX = 3.40282347e38f;

// https://www.researchgate.net/publication/2611491_A_Fast_Voxel_Traversal_Algorithm_for_Ray_Tracing
struct VoxelTraversalData {
    uvec3 current_cell_pos;
    vec3 t_delta, t_max;
    uvec3 step;

    vec3 origin, dir, inv_dir, sgn_dir;
    float t_in, t_out;
    uint axis_in, axis_out;
};
uint getStepAxis(in vec3 t_max) {
    return t_max.x < t_max.y && t_max.x < t_max.z ? 0u : t_max.x >= t_max.y && t_max.y < t_max.z ? 1u : 2u;
}
bool intersectAABB(vec3 _aabb_min, vec3 _aabb_max, vec3 _ray_origin, vec3 _inv_dir, out float t_enter, out float t_exit, out uint axis_enter, out uint axis_exit) {
    vec3 t1 = (_aabb_min - _ray_origin) * _inv_dir;
    vec3 t2 = (_aabb_max - _ray_origin) * _inv_dir;

    vec3 t_mins = min(t1, t2);
    vec3 t_maxs = max(t1, t2);

    t_enter = t_mins[0];
    t_exit = t_maxs[0];
    axis_enter = axis_exit = 0;
    for (uint axis = 1; axis < 3; axis++) {
        if (t_mins[axis] > t_enter) {
            t_enter = t_mins[axis];
            axis_enter = axis;
        }
        if (t_maxs[axis] < t_exit) {
            t_exit = t_maxs[axis];
            axis_exit = axis;
        }
    }
    return t_enter < t_exit && t_exit > 0.;
}
bool initRayTraversal(vec3 _ray_origin, vec3 _ray_dir, out VoxelTraversalData traversal) {
    traversal.origin = _ray_origin;
    traversal.dir = _ray_dir;
    traversal.inv_dir = clamp(1. / traversal.dir, vec3(-FLT_MAX), vec3(FLT_MAX));
    traversal.sgn_dir = sign(traversal.inv_dir);

    // Grid AABB intersection
    float t_enter, t_exit;
    uint axis_enter, axis_exit;
    if (!intersectAABB(grid_pos, grid_pos + grid_size * grid_cell_dims, traversal.origin, traversal.inv_dir, t_enter, t_exit, axis_enter, axis_exit))
        return false;
    t_enter = max(t_enter, 0);

    // ray traversal initialisation
    traversal.origin += traversal.dir * t_enter;
    vec3 enter_pos_grid_ref = (traversal.origin - grid_pos) / grid_cell_dims;
    traversal.current_cell_pos = uvec3(clamp(floor(enter_pos_grid_ref), vec3(0), vec3(grid_size - 1)));

    vec3 next_boundary = vec3(traversal.current_cell_pos) + 0.5 * (1. + traversal.sgn_dir);
    traversal.t_max = (next_boundary - enter_pos_grid_ref) * grid_cell_dims * traversal.inv_dir;
    traversal.t_delta = grid_cell_dims * traversal.inv_dir * traversal.sgn_dir;
    traversal.step = uvec3(ivec3(traversal.sgn_dir));

    traversal.axis_in = axis_enter;
    traversal.axis_out = getStepAxis(traversal.t_max);
    traversal.t_in = 0.;
    traversal.t_out = traversal.t_max[traversal.axis_out];

    return true;
}
bool stepRayTraversal(inout VoxelTraversalData traversal) {
    traversal.current_cell_pos[traversal.axis_out] += traversal.step[traversal.axis_out];
    traversal.t_max[traversal.axis_out] += traversal.t_delta[traversal.axis_out];

    traversal.axis_in = traversal.axis_out;
    traversal.axis_out = getStepAxis(traversal.t_max);
    traversal.t_in = traversal.t_out;
    traversal.t_out = traversal.t_max[traversal.axis_out];

    return !any(greaterThanEqual(traversal.current_cell_pos, grid_size));
}

// ================================================================================================
// ==================================== RAY Traversal FUNCTIONS ===================================
// ================================================================================================
float sampleDensityGridRelative(vec3 p) {
    return texture(grid_cell_densities, p / vec3(grid_size)).r;
}
float sampleDensity(vec3 p) {
    return sampleDensityGridRelative((p - grid_pos) / grid_cell_dims).r;
}

float AIPRayTraversal(vec3 _ray_origin, vec3 _ray_direction) {
    VoxelTraversalData traversal;
    if (!initRayTraversal(_ray_origin, normalize(_ray_direction), traversal))
        return 0.;
    
    float density_sum = 0.;
    uint nb_cells = 0u;
    do {
        density_sum += sampleDensityGridRelative(traversal.current_cell_pos);
        nb_cells++;
    } while (stepRayTraversal(traversal));

    return density_sum / float(nb_cells);
}
float MIPRayTraversal(vec3 _ray_origin, vec3 _ray_direction) {
    VoxelTraversalData traversal;
    if (!initRayTraversal(_ray_origin, normalize(_ray_direction), traversal))
        return 0.;
    
    float max_density = 0.;
    do {
        max_density = max(max_density, sampleDensityGridRelative(traversal.current_cell_pos));
    } while (stepRayTraversal(traversal));

    return max_density;
}
float TotalDensityRayTraversal(vec3 _ray_origin, vec3 _ray_direction) {
    VoxelTraversalData traversal;
    if (!initRayTraversal(_ray_origin, normalize(_ray_direction), traversal))
        return 0.;
    
    float total_density = 0.;
    vec3 p_in = traversal.origin + traversal.t_in * traversal.dir;
    float view_ray_density_in = sampleDensity(traversal.origin + p_in * traversal.dir);
    do {
        float step_len = traversal.t_out - traversal.t_in;
        vec3 p_out = traversal.origin + traversal.t_out * traversal.dir;
        float view_ray_density_out = sampleDensity(traversal.origin + p_out * traversal.dir);
        float step_density = 0.5 * step_len * (view_ray_density_in + view_ray_density_out);
        total_density += step_density;
    } while (stepRayTraversal(traversal));
    
    return total_density;
}

vec4 volumetricRayTraversal(vec3 _ray_origin, vec3 _ray_direction, out VoxelTraversalData traversal) {
    vec3 total_light = vec3(0.);
    float total_density = 0.;

    if (!initRayTraversal(_ray_origin, normalize(_ray_direction), traversal))
        return vec4(0.);

    // TODO: reflection, refraction, etc...: comment récurser ?
    // TODO: optimize le truc parce que là bon: 
    //      intuition: 1ere passe en compute pour calculer un TotalDensityRayTraversal par intersection de grille.
    
    // la vie de ma mère je suis trop smart
    // merci cem yuskel : https://www.youtube.com/watch?v=y4KdxaMC69w&t=3541s
    // merci ça : https://www.scratchapixel.com/lessons/3d-basic-rendering/volume-rendering-for-developers/intro-volume-rendering.html
    // en sah
    vec3 p_in = traversal.origin + traversal.t_in * traversal.dir;
    float view_ray_density_in = sampleDensity(p_in);
    vec3 sun_ray_transmitance_in = exp(-scattering_coefs * TotalDensityRayTraversal(p_in, normalize(sun_pos-p_in)));
    do {
        float step_len = traversal.t_out - traversal.t_in;
        vec3 p_out = traversal.origin + traversal.t_out * traversal.dir;

        float view_ray_density_out = sampleDensity(p_out);
        vec3 sun_ray_transmitance_out = exp(-scattering_coefs * TotalDensityRayTraversal(p_out, normalize(sun_pos-p_out)));

        // On suppose la densité in -> out linéaire. Dans ce cas, ∫_ti^to density dt = dt*ti + dt*0.5*(to-ti) = dt*0.5*(i+o)
        float step_density = 0.5 * step_len * (view_ray_density_in + view_ray_density_out);
        
        vec3 transmittance_view_in = exp(-scattering_coefs * total_density);
        vec3 transmittance_seg = exp(-scattering_coefs * step_density);
        vec3 transmittance_sun = 0.5 * (sun_ray_transmitance_in + sun_ray_transmitance_out);
        
        total_light += transmittance_view_in * (1. - transmittance_seg) * transmittance_sun;
        total_density += step_density;

        p_in = p_out;
        view_ray_density_in = view_ray_density_out;
        sun_ray_transmitance_in = sun_ray_transmitance_out;
    } while (stepRayTraversal(traversal));

    return vec4(total_light, total_density);
}

void main() {
    out_color = vec4(0., 0., 0., 1.);
    for (uint sample_i = 0; sample_i < n_samples; sample_i++) {
        uint sample_seed = sample_i * 2u;
        vec2 sample_offset = n_samples == 1u ? vec2(0.) : vec2(random(vec3(f_uv, float(sample_seed))), random(vec3(f_uv, float(sample_seed + 1u)))) * inv_screen;
        vec2 xy = screenToCamSpace(f_uv + sample_offset);
        vec3 ray_direction = normalize(applyTransformation(vec3(xy, near_plane), 1., viewproj_inverse) - cam_pos);

        VoxelTraversalData traversal;
        vec3 total_light = vec3(0.);
        switch (display_type) {
            case 0: // AIP
                out_color.xyz += AIPRayTraversal(cam_pos, ray_direction);
                break;
            case 1: // MIP
                out_color.xyz += MIPRayTraversal(cam_pos, ray_direction);
                break;
            case 2: // TotalDensity
                out_color.xyz += TotalDensityRayTraversal(cam_pos, ray_direction);
                break;
            case 3: // Volumetric
                vec4 total_light = volumetricRayTraversal(cam_pos, ray_direction, traversal);
                out_color.xyz += total_light.xyz;
                break;
            default: // undefined
                out_color.xyz += vec3(1., 0., 0.);
                break;
        }
    }
    out_color.xyz /= float(n_samples);
}