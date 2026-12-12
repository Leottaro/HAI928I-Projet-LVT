#include "GridBase.hpp"
#include "glm/ext/vector_uint3.hpp"
#include <iostream>
#include <functional>


/*
TODO list :
- Make a version of ForEachCell that uses the return value of the function instead of a pointer (probably won't change much)
- Make pressure solver use density (how ?)
- Incomplete Cholesky (HOW ?)
*/

const float GRAVITY = -9.81f;     // in m.s-2
const float WATER_DENSITY = 1.f;  // in g/mL
const float AIR_DENSITY = 0.02f;  // in g/mL  (greater than real density to simplify the solve)

const float SHARPNESS = 1.03f;



// Interpolate a 3D based grid
float sample(const GridBase<float> & p_field, const glm::vec3 & p_position, const float p_default) {
    glm::ivec3 cell_index = glm::floor(p_position);
    glm::vec3 t = p_position - glm::vec3(cell_index);

    float lx_ly_lz = p_field.getCellOrElse(cell_index, 0.f);
    float hx_ly_lz = p_field.getCellOrElse(cell_index + glm::ivec3(1, 0, 0), 0.f);
    float lx_hy_lz = p_field.getCellOrElse(cell_index + glm::ivec3(0, 1, 0), 0.f);
    float hx_hy_lz = p_field.getCellOrElse(cell_index + glm::ivec3(1, 1, 0), 0.f);
    float lx_ly_hz = p_field.getCellOrElse(cell_index + glm::ivec3(0, 0, 1), 0.f);
    float hx_ly_hz = p_field.getCellOrElse(cell_index + glm::ivec3(1, 0, 1), 0.f);
    float lx_hy_hz = p_field.getCellOrElse(cell_index + glm::ivec3(0, 1, 1), 0.f);
    float hx_hy_hz = p_field.getCellOrElse(cell_index + glm::ivec3(1, 1, 1), 0.f);

    float lx_ly = lerp(lx_ly_lz, lx_ly_hz, t.z);
    float hx_ly = lerp(hx_ly_lz, hx_ly_hz, t.z);
    float lx_hy = lerp(lx_hy_lz, lx_hy_hz, t.z);
    float hx_hy = lerp(hx_hy_lz, hx_hy_hz, t.z);


    float lx = lerp(lx_ly, lx_hy, t.y);
    float hx = lerp(hx_ly, hx_hy, t.y);

    return lerp(lx, hx, t.x);
}


void distribute(GridBase<float> & p_field, const glm::vec3 & p_position, const float p_value) {
    glm::ivec3 cell_index = glm::floor(p_position);
    glm::vec3 t = p_position - glm::vec3(cell_index);

    p_field.getCellRef(glm::clamp(cell_index, glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += t.x * t.y * t.z * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(1, 0, 0), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += (1.f - t.x) * t.y * t.z * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(0, 1, 0), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += t.x * (1.f - t.y) * t.z * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(1, 1, 0), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += (1.f - t.x) * (1.f - t.y) * t.z * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(0, 0, 1), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += t.x * t.y * (1.f - t.z) * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(1, 0, 1), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += (1.f - t.x) * t.y * (1.f - t.z) * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(0, 1, 1), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += t.x * (1.f - t.y) * (1.f - t.z) * p_value;
    p_field.getCellRef(glm::clamp(cell_index + glm::ivec3(1, 1, 1), glm::ivec3(0, 0, 0), glm::ivec3(p_field.getSize()) - 1)) += (1.f - t.x) * (1.f - t.y) * (1.f - t.z) * p_value;
}


// Convert the % of water of the cell into physical density used for formulas
float LegacygetPhysicalDensity(const float d) {
    return lerp(AIR_DENSITY, WATER_DENSITY, std::clamp(d, 0.f, 1.f));
}


// Iterate over neighbors of a cell
inline void forEachNeighbor(const glm::uvec3 & cell, const std::function<void(const glm::uvec3 &)> f) {
    glm::uvec3 neighbor = cell;

    neighbor.x = cell.x + 1u;
    f(neighbor);
    neighbor.x = cell.x - 1u;
    f(neighbor);
    neighbor.x = cell.x;

    neighbor.y = cell.y + 1u;
    f(neighbor);
    neighbor.y = cell.y - 1u;
    f(neighbor);
    neighbor.y = cell.y;

    neighbor.z = cell.z + 1u;
    f(neighbor);
    neighbor.z = cell.z - 1u;
    f(neighbor);
    neighbor.z = cell.z;
}


// Iterate over neighbors of a cell
// Because of the nature of staggered grids, the positive side of a cell share the same index, but the negative side has -1 on that axis
inline void forEachNeighborStaggered(
    const glm::uvec3 & cell,
    const std::function<void(const glm::uvec3 &, const float)> f,
    const GridBase<float> & grid_x,
    const GridBase<float> & grid_y,
    const GridBase<float> & grid_z,
    const float default_value = 0.f
) {
    glm::uvec3 neighbor = cell;

    neighbor.x = cell.x + 1u;
    f(neighbor, grid_x.getCellOrElse(cell, default_value));
    neighbor.x = cell.x - 1u;
    f(neighbor, grid_x.getCellOrElse(neighbor, default_value));
    neighbor.x = cell.x;

    neighbor.y = cell.y + 1u;
    f(neighbor, grid_y.getCellOrElse(cell, default_value));
    neighbor.y = cell.y - 1u;
    f(neighbor, grid_y.getCellOrElse(neighbor, default_value));
    neighbor.y = cell.y;

    neighbor.z = cell.z + 1u;
    f(neighbor, grid_z.getCellOrElse(cell, default_value));
    neighbor.z = cell.z - 1u;
    f(neighbor, grid_z.getCellOrElse(neighbor, default_value));
    neighbor.z = cell.z;
}



// TODO : Replace with mem::copy
/*void replace(GridBase<float> & p_old_field, const GridBase<float> & p_new_field) {
    // p_old_field.getDataVector() = p_new_field.getDataVector();
    // p_old_field = p_new_field;

    p_old_field.forEachCell(
        [&](size_t index, float & quantity){
            quantity = p_new_field.getDataVector()[index];
        }
    );
}*/