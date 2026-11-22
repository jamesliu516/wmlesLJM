#include <AMReX_LevelBld.H>
#include <GeometryLevel.H>

using namespace amrex;

class GeometryBld
    :
    public LevelBld
{
    void variableSetUp () override;
    void variableCleanUp () override;
    AmrLevel *operator() () override;
    AmrLevel *operator() (Amr&            papa,
                          int             lev,
                          const Geometry& level_geom,
                          const BoxArray& ba,
                          const DistributionMapping& dm,
                          Real            time) override;
};

GeometryBld geometry_bld;

LevelBld*
getLevelBld ()
{
    return &geometry_bld;
}

void
GeometryBld::variableSetUp ()
{
    GeometryLevel::variableSetUp();
}

void
GeometryBld::variableCleanUp ()
{
    GeometryLevel::variableCleanUp();
}

AmrLevel*
GeometryBld::operator() ()
{
    return new GeometryLevel;
}

AmrLevel*
GeometryBld::operator() (Amr&            papa,
                         int             lev,
                         const Geometry& level_geom,
                         const BoxArray& ba,
                         const DistributionMapping& dm,
                         Real            time)
{
    return new GeometryLevel(papa, lev, level_geom, ba, dm, time);
}
