#pragma once

#include "glm/ext/vector_uint3.hpp"
#include <glm/glm.hpp>
#include <Grid.hpp>


// A class holding the minimal things needed to render and process a fluid grid : constructors, density getters, update, some presets, ...

class FluidGrid {
private:
    glm::uvec3 m_size;   // The size of the density grid
    GridBase<float> m_density;

public:

    

    inline const glm::uvec3 & getSize() const { return m_size; }
    inline size_t getCellCount() const { return m_size.x * m_size.y * m_size.z; }


    inline const GridBase<float> & getDensityVector() const {
        return m_density;
    };

    



};