#pragma once

#include "glm/ext/vector_int3.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <qvector3d.h>
#include <vector>

#include <QVector3D>

// Linear interpolation from p_from to p_to
template <typename T>
T lerp(const T & p_from, const T & p_to, const float p_weight) {
    return p_from + p_weight * (p_to - p_from);
}

template<typename CellData>
class GridBase {
protected:
    glm::uvec3 m_size;             // The dimensions of the grid
    std::vector<CellData> m_data;  // The raw data vector

public:
    //       ___             _               _
    //      / __|___ _ _  __| |_ _ _ _  _ __| |_ ___ _ _ ___
    //     | (__/ _ \ ' \(_-<  _| '_| || / _|  _/ _ \ '_(_-<
    //      \___\___/_||_/__/\__|_|  \_,_\__|\__\___/_| /__/
    //

    GridBase(const glm::uvec3& p_size, const CellData& p_default = CellData{}):
        m_size(p_size),
        m_data(p_size.x * p_size.y * p_size.z, p_default)
    {}

    //      ____   ___         _
    //     |_  /  / _ \ _ _ __| |___ _ _
    //      / /  | (_) | '_/ _` / -_) '_|
    //     /___|  \___/|_| \__,_\___|_|
    //

    // Convert a cell position as a uvec3 to its index in the stored m_data vector
    inline uint cellPosToIndex(glm::u64vec3 p_cell_pos) const {
        return p_cell_pos.z * m_size.x * m_size.y + p_cell_pos.y * m_size.x + p_cell_pos.x;
    }

    //       ___     _   _                __       ___      _   _
    //      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
    //     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
    //      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
    //

    inline const std::vector<CellData> & getDataVector() const {
        return m_data;
    }

    inline std::vector<CellData> & getDataVector() {
        return m_data;
    }

    inline const glm::uvec3& getSize() const {
        return m_size;
    }

    // The number of cells in the grid
    inline size_t getCellCount() const {
        return m_size.x * m_size.y * m_size.z;
    }

    // Get the value of a specific cell
    inline CellData getCell(const glm::uvec3& p_cell_pos) const {
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    inline CellData getCell(size_t p_index) const{
        return m_data[p_index];
    }

    inline void setCell(const glm::uvec3 & p_cell, const CellData & p_value) {
        m_data[cellPosToIndex(p_cell)] = p_value;
    }

    // Read a value in a grid, or return a default value if out of bound.
    // Negative coordinates will underflow to MAX_UINT which will always be outside of the grid.
    inline CellData getCellOrElse(const glm::uvec3 & p_cell_pos, const CellData& p_else) const {
        return
            (uint(p_cell_pos.x) >= m_size.x or uint(p_cell_pos.y) >= m_size.y or uint(p_cell_pos.z) >= m_size.z)
        ?
            p_else
        :
            getCell(p_cell_pos)
        ;
    }

    // Get reference to cell
    inline const CellData & getCellRef(const glm::uvec3 & p_cell_pos) const{
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    inline CellData & getCellRef(const glm::uvec3 & p_cell_pos){
        return m_data[cellPosToIndex(p_cell_pos)];
    }

    // inline uint posToIndex(const QVector3D& _pos) const { return cellPosToIndex(posToCellPos(_pos)); }


    //      ___             _   _               _
    //     | __|  _ _ _  __| |_(_)___ _ _  __ _| |
    //     | _| || | ' \/ _|  _| / _ \ ' \/ _` | |
    //     |_| \_,_|_||_\__|\__|_\___/_||_\__,_|_|
    //

    // Some higher order functions, to iterate on each cell, with various signatures.
    //
    // Functions of shape "setEachCell" use the return value of the function to set the value.
    // Functions of shape "forEachCell" take a pointer to the value.

    // function of shape f(cell)
    inline void setEachCell(const std::function<CellData(const glm::uvec3 &)> p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    m_data[i] = p_function(cell_pos);
                }
            }
        }
    }

    inline void setEachCell(const CellData & p_value) {
        m_data.assign(getCellCount(), p_value);
    }

    // function of shape f(data_ptr)
    inline void forEachCell(const std::function<void(CellData&)>& p_function) {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(m_data[i]);
    }

    inline void forEachCell(const std::function<void(const CellData&)>& p_function) const {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(m_data[i]);
    }

    inline void forEachCell(const std::function<void(size_t, CellData&)>& p_function) {
        for (size_t i = 0; i < getCellCount(); i++)
            p_function(i, m_data[i]);
    }

    inline void forEachCell(const std::function<void(const glm::uvec3&, CellData&)>& p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    p_function(cell_pos, m_data[i]);
                }
            }
        }
    }

    // This function doesn't explore the grid in the order it is stored in, and so causes cache misses.
    // When knowing the position in the grid as a (x, y, z) isn't needed, use the other signature instead
    inline void forEachCell(const std::function<void(size_t, const glm::uvec3&, CellData&)>& p_function) {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    p_function(i, cell_pos, m_data[i]);
                }
            }
        }
    }

    inline void forEachCell(const std::function<void(size_t, const CellData&)>& _f) const {
        for (size_t i = 0; i < getCellCount(); i++)
            _f(i, getCell(i));
    }

    inline void forEachCell(const std::function<void(size_t, const glm::uvec3&, const CellData&)>& _f) const {
        glm::uvec3 cell_pos;
        for (cell_pos.z = 0; cell_pos.z < m_size.z; cell_pos.z++) {
            for (cell_pos.y = 0; cell_pos.y < m_size.y; cell_pos.y++) {
                for (cell_pos.x = 0; cell_pos.x < m_size.x; cell_pos.x++) {
                    size_t i = cellPosToIndex(cell_pos);
                    _f(i, cell_pos, getCell(i));
                }
            }
        }
    }
};


float sample(const GridBase<float> & p_field, const glm::vec3 & p_position, const float p_default = 0.f);


struct SurroundingPressureData {
    float conductance;
    float weighted_pressure;
};


class LegacyEulerianFluidGrid {
    glm::uvec3 m_size;  // The size of grid in voxel count

    // Information regarding the grid in the world
    glm::vec3 m_world_pos;
    glm::vec3 m_world_cell_size;

    // Physics property
    float m_voxel_size;
    float m_target_water;
    // float m_density;

    // Data
    // Static grids that shouldn't change through the simulation (or at least through a simulation step)
    GridBase<uint8_t> m_fluid;  // A grid that stores if the cell is fluid or not (ie not solid walls)
    GridBase<uint8_t> m_neighbor_count;  // The number of fluid neighbors to each cell

    // Variable grids commonly used in the simulation
    GridBase<float> m_density;
    GridBase<float> m_velocity_x;
    GridBase<float> m_velocity_y;
    GridBase<float> m_velocity_z;

    // These grids are here to act as cache or to avoir reallocation, and most of the time should not be used as actual values for pressure and divergence
    // If you need a clean value, use the corresponding functions that actually compute those
    // If you use them, make sure they are initialized to something that makes sense for the iteration
    GridBase<float> m_pressure;
    GridBase<float> m_conductance_x;
    GridBase<float> m_conductance_y;
    GridBase<float> m_conductance_z;
    GridBase<glm::vec3> m_divergence;

private:
    void updateNeighborCount();

public:
    //       ___             _               _
    //      / __|___ _ _  __| |_ _ _ _  _ __| |_ ___ _ _ ___
    //     | (__/ _ \ ' \(_-<  _| '_| || / _|  _/ _ \ '_(_-<
    //      \___\___/_||_/__/\__|_|  \_,_\__|\__\___/_| /__/
    //

    LegacyEulerianFluidGrid(const glm::uvec3& p_size):
        m_size(p_size),
        m_world_pos({-0.5f, -0.5f, -0.5f}),
        m_world_cell_size(1.f / p_size.x, 1.f / p_size.y, 1.f / p_size.z),

        m_fluid(p_size, 1u),
        m_neighbor_count(p_size, 0),

        m_density(p_size, 0.f),
        m_velocity_x(p_size - glm::uvec3(1, 0, 0), 0.f),
        m_velocity_y(p_size - glm::uvec3(0, 1, 0), 0.f),
        m_velocity_z(p_size - glm::uvec3(0, 0, 1), 0.f),
        

        m_pressure(p_size, 0.f),
        m_conductance_x(p_size - glm::uvec3(1, 0, 0), 0.f),
        m_conductance_y(p_size - glm::uvec3(0, 1, 0), 0.f),
        m_conductance_z(p_size - glm::uvec3(0, 0, 1), 0.f),
        m_divergence(p_size, glm::vec3(0.f, 0.f, 0.f))
    {
        updateNeighborCount();
    }
    LegacyEulerianFluidGrid(uint p_size_x, uint p_size_y, uint p_size_z) : LegacyEulerianFluidGrid(glm::uvec3{p_size_x, p_size_y, p_size_z}) {}
    LegacyEulerianFluidGrid(uint p_size) : LegacyEulerianFluidGrid(glm::uvec3{p_size, p_size, p_size}) {}

    // EulerianFluidGrid(){}

    //       ___     _   _                __       ___      _   _
    //      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
    //     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
    //      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
    //

    inline const GridBase<float> & getDensity() const {
        return m_density;
    }

    inline GridBase<float> & getDensity() {
        return m_density;
    }

    inline const GridBase<uint8_t> & getFluid() const {
        return m_fluid;
    }

    inline GridBase<uint8_t> & getFluid() {
        return m_fluid;
    }

    inline const GridBase<float> & getPressure() const {
        return m_pressure;
    }

    inline GridBase<float> & getPressure() {
        return m_pressure;
    }

    inline glm::ivec3 getSize() const {
        return m_size;
    }

    inline glm::vec3 getWorldPos() const {
        return m_world_pos;
    }

    inline void setWorldPos(const glm::vec3 & p_world_pos) {
        m_world_pos = p_world_pos;
    }

    inline glm::vec3 getWorldCellSize() const {
        return m_world_cell_size;
    }

    inline void setWorldCellSize(const glm::vec3 & p_world_cell_size) {
        m_world_cell_size = p_world_cell_size;
    }

    inline bool isCellInBounds(const glm::ivec3 & p_cell) const {
        return p_cell.x >= 0 and p_cell.y >= 0 and p_cell.z >= 0 and uint(p_cell.x) < m_size.x and uint(p_cell.y) < m_size.y and uint(p_cell.z) < m_size.z;
    }

    inline bool isCellFluid(const glm::ivec3 & p_cell) const {
        return m_fluid.getCellOrElse(p_cell, 0u) != 0u;
    }

    float computeFluidVolume() const;

    inline uint getCellFluidNeighborsCount(const glm::ivec3 & p_cell) const {
        uint count = 0u;
        count += isCellFluid(p_cell + glm::ivec3(-1, 0, 0)) ? 1 : 0;
        count += isCellFluid(p_cell + glm::ivec3(+1, 0, 0)) ? 1 : 0;
        count += isCellFluid(p_cell + glm::ivec3(0, -1, 0)) ? 1 : 0;
        count += isCellFluid(p_cell + glm::ivec3(0, +1, 0)) ? 1 : 0;
        count += isCellFluid(p_cell + glm::ivec3(0, 0, -1)) ? 1 : 0;
        count += isCellFluid(p_cell + glm::ivec3(0, 0, +1)) ? 1 : 0;
        return count;
    }

    float getCellDivergence(const glm::uvec3 & p_cell_index) const;
    glm::vec3 getCellDivergenceVector(const glm::uvec3 & p_cell_index) const;

    SurroundingPressureData getCellSurroundingPressureData(const glm::uvec3 & p_cell) const;

    // (0.f, 0.f, 0.f) corresponds to the center of the (0, 0, 0) cell
    glm::vec3 sampleVelocity(const glm::vec3 & p_position) const;



    //      ___ _           _
    //     | _ \ |_ _  _ __(_)__ ___
    //     |  _/ ' \ || (_-< / _(_-<
    //     |_| |_||_\_, /__/_\__/__/
    //              |__/


    // Integrate velocity using acceleration
    void integrateVelocity(float p_delta_time);


    // Move around all quantities of the fluid
    GridBase<float> advect(const GridBase<float> & p_field, const float p_delta_time, const glm::vec3 & p_offset, const bool clamp) const;
    void advection(float p_delta_time);


    // Integrate physics by one time step
    void update(float p_delta_time);

    void computeConductance();
    void pressureSolverStep(const float p_delta_time);
    void solvePressure(const float p_delta_time);
    void projection(const float p_delta_time);

    void beginStep();
    void endStep();

    //       ___  _   _
    //      / _ \| |_| |_  ___ _ _
    //     | (_) |  _| ' \/ -_) '_|
    //      \___/ \__|_||_\___|_|
    //
    void randomizeDensity() {
        m_density.forEachCell(
            [](float & density) {
                density = static_cast<float>(rand()) / RAND_MAX;
            }
        );

        m_target_water = computeFluidVolume();
    }

    void setDensity(const float p_density) {
        m_density.forEachCell(
            [p_density](float & density) {
                density = p_density;
            }
        );

        m_target_water = computeFluidVolume();
    }

    void topHalfPreset();
};