#pragma once

#include "GridBase.hpp"

#include "glm/ext/vector_uint3.hpp"
#include <glm/glm.hpp>

#include <Eigen/SparseCore>
#include <Eigen/IterativeLinearSolvers>


const uint8_t CELL_SOLID = 0u;
const uint8_t CELL_FLUID = 1u;
const uint8_t CELL_AIR   = 2u;


// A class holding the minimal things needed to render and process a fluid grid : constructors, density getters, update, some presets, ...
// position (0., 0., 0.) correspond to the center of the cell of index 0.


class FluidGrid {
protected:
    glm::uvec3 m_size;   // The size of the density grid

    // Information regarding the grid in the world
    glm::vec3 m_world_pos;
    glm::vec3 m_world_cell_size;

    bool m_variable_density;

    // Data
    // Static grids that shouldn't change through the simulation (or at least through a simulation step)
    GridBase<uint8_t> m_state;             // A grid that stores the kind of cell this is : 0 for solid, 1 for fluid, 2 for cell
    GridBase<uint8_t> m_neighbor_count;    // The number of fluid neighbors to each cell
    std::vector<glm::uvec3> m_sources;     // Cells that must always contain water
    std::vector<glm::uvec3> m_voids;       // Cells that must never contain water

    // Variable grids commonly used in the simulation
    GridBase<float> m_density;
    GridBase<float> m_velocity_x;
    GridBase<float> m_velocity_y;
    GridBase<float> m_velocity_z;
    GridBase<float> m_weight_x;
    GridBase<float> m_weight_y;
    GridBase<float> m_weight_z;

    // These grids are here to act as cache or to avoir reallocation, and most of the time should not be used as actual values for pressure and divergence
    // If you need a clean value, use the corresponding functions that actually compute those
    // If you use them, make sure they are initialized to something that makes sense for the iteration
    GridBase<float> m_pressure;
    GridBase<float> m_conductance_x;
    GridBase<float> m_conductance_y;
    GridBase<float> m_conductance_z;
    GridBase<glm::vec3> m_divergence;

    // Solver
    Eigen::ConjugateGradient<Eigen::SparseMatrix<float>, Eigen::Lower | Eigen::Upper> m_solver;
    Eigen::VectorXf m_solver_x;
    Eigen::VectorXf m_solver_b;
    Eigen::SparseMatrix<float> m_solver_A;

    //       ___             _               _
    //      / __|___ _ _  __| |_ _ _ _  _ __| |_ ___ _ _ ___
    //     | (__/ _ \ ' \(_-<  _| '_| || / _|  _/ _ \ '_(_-<
    //      \___\___/_||_/__/\__|_|  \_,_\__|\__\___/_| /__/
    //

    FluidGrid(const glm::uvec3 & p_size);

    //       ___     _   _                __       ___      _   _
    //      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
    //     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
    //      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
    //

    inline bool isCellSolid(const glm::uvec3 & p_cell) const {
        return m_state.getCellOrElse(p_cell, CELL_SOLID) == CELL_SOLID;
    }

    inline bool isCellFluid(const glm::uvec3 & p_cell) const {
        return m_state.getCellOrElse(p_cell, CELL_SOLID) == CELL_FLUID;
    }

   inline bool isCellAir(const glm::uvec3 & p_cell) const {
        return m_state.getCellOrElse(p_cell, CELL_SOLID) == CELL_AIR;
    }

    inline glm::vec3 worldToGrid(const glm::vec3 & world_pos) const {
        return (world_pos - m_world_pos) / m_world_cell_size + glm::vec3(0.5f);
    }

    inline glm::vec3 gridToWorld(const glm::vec3 & grid_pos) const {
        return (grid_pos - glm::vec3(0.5f)) * m_world_cell_size + m_world_pos;
    }


    // Interpolate the velocity in between grid indices.
    glm::vec3 sampleVelocity(const glm::vec3 & p_position) const;
    void distributeVelocity(const glm::vec3 & p_position, const glm::vec3 & p_velocity);
    void distributeWeightedVelocity(const glm::vec3 & p_position, const glm::vec3 & p_velocity);
    void weightVelocity();  // divide velocity by weight along each axis;


    //      ___       _   _
    //     | _ ) __ _| |_(_)_ _  __ _
    //     | _ \/ _` | / / | ' \/ _` |
    //     |___/\__,_|_\_\_|_||_\__, |
    //                          |___/

    void bakeNeighborCount();
    void bakeConductance();
    void bakeDivergence();


    //      ___                              ___      _
    //     | _ \_ _ ___ _______  _ _ _ ___  / __| ___| |_ _____ _ _
    //     |  _/ '_/ -_|_-<_-< || | '_/ -_) \__ \/ _ \ \ V / -_) '_|
    //     |_| |_| \___/__/__/\_,_|_| \___| |___/\___/_|\_/\___|_|
    //

    void pressureSolverStep(const float p_delta_time);
    void solvePressure(const float p_delta_time);


    //      ___ _           _
    //     | _ \ |_ _  _ __(_)__ ___
    //     |  _/ ' \ || (_-< / _(_-<
    //     |_| |_||_\_, /__/_\__/__/
    //              |__/

    // The main steps of the physics simulation
    virtual void advection(const float p_delta_time) = 0;      // Move things around
    void fillSolidCells();
    virtual void integrateVelocity(const float p_delta_time);  // Integrate external forces (gravity, wind, ...)
    void projection(const float p_delta_time);                 // Make fluid incompressible
    virtual void endStep() = 0;                                // Housekeeping (fix volume if necessary)


public:

    //       ___     _   _                __       ___      _   _
    //      / __|___| |_| |_ ___ _ _ ___ / _|___  / __| ___| |_| |_ ___ _ _ ___
    //     | (_ / -_)  _|  _/ -_) '_(_-< > _|_ _| \__ \/ -_)  _|  _/ -_) '_(_-<
    //      \___\___|\__|\__\___|_| /__/ \_____|  |___/\___|\__|\__\___|_| /__/
    //

    inline const glm::uvec3 & getSize() const {
        return m_size;
    }

    inline size_t getCellCount() const {
        return m_size.x * m_size.y * m_size.z;
    }

    inline const GridBase<float> & getDensityGrid() const {
        return m_density;
    };

    inline const GridBase<uint8_t> & getStateGrid() const {
        return m_state;
    }

    inline glm::vec3 getWorldPos() const {
        return m_world_pos;
    }

    inline glm::vec3 getWorldCellSize() const {
        return m_world_cell_size;
    }


    //      ___                 _
    //     | _ \_ _ ___ ___ ___| |_ ___
    //     |  _/ '_/ -_|_-</ -_)  _(_-<
    //     |_| |_| \___/__/\___|\__/__/
    //

    // Solid grid preset

    void presetVoxelsEmpty();
    void presetVoxelsSphere();

    void presetDensityEmpty();
    void presetDensityTopHalf();
    void presetDensityRandom();

    void presetVelocityNull();
    void presetVelocityWave();

    void presetTopHalf();
    void presetSphere();

    // Call after a preset
    virtual void afterPreset();



    //      ___ _           _
    //     | _ \ |_ _  _ __(_)__ ___
    //     |  _/ ' \ || (_-< / _(_-<
    //     |_| |_||_\_, /__/_\__/__/
    //              |__/

    // Step the simulation one step forward in time
    void update(const float p_delta_time);
};