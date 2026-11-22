#ifndef GEOMETRY_LEVEL_H_
#define GEOMETRY_LEVEL_H_

#include <AMReX_AmrLevel.H>
#include <AMReX_BCRec.H>

using namespace amrex;

//
// Minimal AmrLevel for a multi-level EB geometry test.
//
// The state has two cell-centred components, both filled from the EB data of
// the level's EBFArrayBoxFactory:
//     comp 0: vfrac     (fluid volume fraction, 0 <= vfrac <= 1)
//     comp 1: cell_type (2 = regular, 1 = cut, 0 = covered)
//
// There is no time evolution: advance() just returns dt.  The AMR hierarchy is
// created by the usual Amr driver and refined where cut cells are detected
// (refine_cutcells), so 4 levels of local refinement can be requested from the
// inputs file with amr.max_level / amr.ref_ratio.
//
class GeometryLevel
    :
    public amrex::AmrLevel
{
public:

    GeometryLevel ();
    GeometryLevel (amrex::Amr&            papa,
                   int                    lev,
                   const amrex::Geometry& level_geom,
                   const amrex::BoxArray& bl,
                   const amrex::DistributionMapping& dm,
                   amrex::Real            time);
    ~GeometryLevel () override;

    GeometryLevel (const GeometryLevel& rhs) = delete;
    GeometryLevel (GeometryLevel&& rhs) = delete;
    GeometryLevel& operator= (const GeometryLevel& rhs) = delete;
    GeometryLevel& operator= (GeometryLevel&& rhs) = delete;

    std::string thePlotFileType () const override {
        return {"HyperCLaw-V1.1"};
    }

    void init (amrex::AmrLevel& old) override;
    void init () override;
    void initData () override;

    amrex::Real advance (amrex::Real time,
                         amrex::Real dt,
                         int  iteration,
                         int  ncycle) override;

    void computeInitialDt (int                                 finest_level,
                           int                                 sub_cycle,
                           amrex::Vector<int>&                  n_cycle,
                           const amrex::Vector<amrex::IntVect>& ref_ratio,
                           amrex::Vector<amrex::Real>&          dt_level,
                           amrex::Real                         stop_time) override;

    void computeNewDt (int                                 finest_level,
                       int                                 sub_cycle,
                       amrex::Vector<int>&                  n_cycle,
                       const amrex::Vector<amrex::IntVect>& ref_ratio,
                       amrex::Vector<amrex::Real>&          dt_min,
                       amrex::Vector<amrex::Real>&          dt_level,
                       amrex::Real                         stop_time,
                       int                                 post_regrid_flag) override;

    void errorEst (amrex::TagBoxArray& tags,
                   int                 clearval,
                   int                 tagval,
                   amrex::Real         time,
                   int                 n_error_buf = 0,
                   int                 ngrow = 0) override;

    void post_regrid (int lbase, int new_finest) override;

    void post_init (amrex::Real stop_time) override;

    // Define data descriptors.
    static void variableSetUp ();

    // Cleanup data descriptors at end of run.
    static void variableCleanUp ();

    static int numGrow()  { return NUM_GROW; }
    static int numState() { return NUM_STATE; }

protected:

    static void read_params ();

    GeometryLevel& getLevel (int lev) {
        return dynamic_cast<GeometryLevel&>(parent->getLevel(lev));
    }

    // Fill the level's state from the EB data (exact vfrac / cell_type).
    void fillFromEB ();

    // Print regular/cut/covered counts and fluid volume for this level.
    void printLevelStats ();

    static constexpr int NUM_GROW  = 5;
    static constexpr int NUM_STATE = 2;

    enum StateDataType {
        State_Type = 0
    };
    static int num_state_data_types;

    static int refine_cutcells;

    // On coarse levels the STL body can be smaller than a cell, so no cut
    // cells are found and nothing would be refined.  For levels
    // <= refine_box_max_lev we therefore also tag a box around the body.
    static bool has_refine_box;
    static int  refine_box_max_lev;
    static amrex::RealVect refine_box_lo;
    static amrex::RealVect refine_box_hi;
};

// Build the EB2 index space for the finest level.  The eb2.* runtime
// parameters select the geometry (e.g. eb2.geom_type = stl + eb2.stl_file).
void initialize_EB2 (const amrex::Geometry& geom, int required_level, int max_level);

void geometry_bcfill (amrex::Box const& bx, amrex::FArrayBox& data,
                      int dcomp, int numcomp,
                      amrex::Geometry const& geom, amrex::Real time,
                      const amrex::Vector<amrex::BCRec>& bcr, int bcomp,
                      int scomp);

#endif
