#include <GeometryLevel.H>
#include <GeometryEBGeometry.H>

#include <AMReX_ParmParse.H>
#include <AMReX_EB2.H>
#include <AMReX_EBFabFactory.H>
#include <AMReX_EBMFInterpolater.H>
#include <AMReX_EBAmrUtil.H>
#include <AMReX_StateDescriptor.H>
#include <AMReX_StateData.H>
#include <AMReX_Reduce.H>
#include <AMReX_Print.H>
#include <AMReX_ParallelDescriptor.H>

using namespace amrex;

// AMReX calls amrex_probinit (a weak symbol) from Amr::init because the
// default probin_file is "probin"; every Amr code must provide this hook.
extern "C" {
    void amrex_probinit (const int* /*init*/,
                         const int* /*name*/,
                         const int* /*namelen*/,
                         const amrex_real* /*problo*/,
                         const amrex_real* /*probhi*/)
    {
        // Nothing problem-dependent to initialize for the geometry test.
    }
}

int GeometryLevel::num_state_data_types = 0;
int GeometryLevel::refine_cutcells = 1;
bool GeometryLevel::has_refine_box = false;
int  GeometryLevel::refine_box_max_lev = 1;
RealVect GeometryLevel::refine_box_lo = RealVect::TheZeroVector();
RealVect GeometryLevel::refine_box_hi = RealVect::TheZeroVector();

GeometryLevel::GeometryLevel () = default;

GeometryLevel::GeometryLevel (Amr&            papa,
                              int             lev,
                              const Geometry& level_geom,
                              const BoxArray& bl,
                              const DistributionMapping& dm,
                              Real            time)
    : AmrLevel(papa,lev,level_geom,bl,dm,time)
{
    // The EB factory (and hence the exact EB data of this level) already
    // exists at this point, so print the per-level geometry statistics.
    printLevelStats();
}

GeometryLevel::~GeometryLevel () = default;

void
GeometryLevel::init (AmrLevel& old)
{
    auto& oldlev = dynamic_cast<GeometryLevel&>(old);

    Real dt_new    = parent->dtLevel(level);
    Real cur_time  = oldlev.state[State_Type].curTime();
    Real prev_time = oldlev.state[State_Type].prevTime();
    Real dt_old    = cur_time - prev_time;
    setTimeLevel(cur_time,dt_old,dt_new);

    MultiFab& S_new = get_new_data(State_Type);
    FillPatch(old,S_new,0,cur_time,State_Type,0,NUM_STATE);

    // Replace the interpolated values with the exact EB data of this level.
    fillFromEB();
}

void
GeometryLevel::init ()
{
    Real dt        = parent->dtLevel(level);
    Real cur_time  = getLevel(level-1).state[State_Type].curTime();
    Real prev_time = getLevel(level-1).state[State_Type].prevTime();
    Real dt_old = (cur_time - prev_time)/static_cast<Real>(parent->MaxRefRatio(level-1));
    setTimeLevel(cur_time,dt_old,dt);

    MultiFab& S_new = get_new_data(State_Type);
    FillCoarsePatch(S_new,0,cur_time,State_Type,0,NUM_STATE);

    // Replace the coarse-patch values with the exact EB data of this level.
    fillFromEB();
}

void
GeometryLevel::initData ()
{
    BL_PROFILE("GeometryLevel::initData()");
    fillFromEB();
}

Real
GeometryLevel::advance (Real /*time*/, Real dt, int /*iteration*/, int /*ncycle*/)
{
    // Geometry test only: there is nothing to evolve.
    return dt;
}

void
GeometryLevel::computeInitialDt (int                   finest_level,
                                 int                   /*sub_cycle*/,
                                 Vector<int>&          n_cycle,
                                 const Vector<IntVect>& /*ref_ratio*/,
                                 Vector<Real>&         dt_level,
                                 Real                  /*stop_time*/)
{
    for (int i = 0; i <= finest_level; ++i) {
        n_cycle[i]  = 1;
        dt_level[i] = 1.0e-3_rt;
    }
}

void
GeometryLevel::computeNewDt (int                   finest_level,
                             int                   /*sub_cycle*/,
                             Vector<int>&          n_cycle,
                             const Vector<IntVect>& /*ref_ratio*/,
                             Vector<Real>&         dt_min,
                             Vector<Real>&         dt_level,
                             Real                  /*stop_time*/,
                             int                   /*post_regrid_flag*/)
{
    for (int i = 0; i <= finest_level; ++i) {
        n_cycle[i]  = 1;
        dt_min[i]   = 1.0e-3_rt;
        dt_level[i] = 1.0e-3_rt;
    }
}

void
GeometryLevel::errorEst (TagBoxArray& tags, int, int, Real /*time*/, int, int)
{
    BL_PROFILE("GeometryLevel::errorEst()");

    if (refine_cutcells) {
        const MultiFab& S_new = get_new_data(State_Type);
        amrex::TagCutCells(tags, S_new);
    }

    // On the coarse levels the body can be smaller than a cell, in which case
    // there are no cut cells to tag.  Tag a box around the body instead so
    // that the hierarchy is refined until the geometry becomes visible.
    if (has_refine_box && level <= refine_box_max_lev)
    {
        const auto problo = geom.ProbLoArray();
        const auto dx = geom.CellSizeArray();
        const RealVect blo = refine_box_lo;
        const RealVect bhi = refine_box_hi;

        auto const& tagma = tags.arrays();
        ParallelFor(tags,
        [=] AMREX_GPU_DEVICE (int box_no, int i, int j, int k) noexcept
        {
            RealVect pos {AMREX_D_DECL((i+0.5)*dx[0]+problo[0],
                                       (j+0.5)*dx[1]+problo[1],
                                       (k+0.5)*dx[2]+problo[2])};
            bool inside = true;
            for (int d = 0; d < AMREX_SPACEDIM; ++d) {
                inside = inside && (pos[d] >= blo[d]) && (pos[d] <= bhi[d]);
            }
            if (inside) {
                tagma[box_no](i,j,k) = TagBox::SET;
            }
        });
        Gpu::streamSynchronize();
    }
}

void
GeometryLevel::post_regrid (int /*lbase*/, int /*new_finest*/)
{
}

void
GeometryLevel::post_init (Real /*stop_time*/)
{
}

void
GeometryLevel::fillFromEB ()
{
    MultiFab& S_new = get_new_data(State_Type);
    auto const& ebfactory = dynamic_cast<EBFArrayBoxFactory const&>(Factory());

    // Volume fraction
    MultiFab::Copy(S_new, ebfactory.getVolFrac(), 0, 0, 1, 0);

    // Cell type: 2 = regular, 1 = cut, 0 = covered
    auto const& ebdata = ebfactory.getEBDataArrays();
    auto const& ct = S_new.arrays();
    amrex::ParallelFor(S_new,
    [=] AMREX_GPU_DEVICE (int b, int i, int j, int k) noexcept
    {
        auto flag = ebdata.get<EBData_t::cellflag>(b,i,j,k);
        ct[b](i,j,k,1) = flag.isRegular() ? Real(2.0)
                       : (flag.isSingleValued() ? Real(1.0) : Real(0.0));
    });
    amrex::Gpu::streamSynchronize();
}

void
GeometryLevel::printLevelStats ()
{
    auto const& ebfactory = dynamic_cast<EBFArrayBoxFactory const&>(Factory());
    const MultiFab& vfrac = ebfactory.getVolFrac();
    auto const& ebdata = ebfactory.getEBDataArrays();

    const auto dx = geom.CellSizeArray();
    const Real dv = AMREX_D_TERM(dx[0], *dx[1], *dx[2]);

    auto r = ParReduce(TypeList<ReduceOpSum,ReduceOpSum,ReduceOpSum>{},
                       TypeList<Long,Long,Long>{}, vfrac, IntVect(0),
    [=] AMREX_GPU_DEVICE (int b, int i, int j, int k) noexcept
        -> GpuTuple<Long,Long,Long>
    {
        auto flag = ebdata.get<EBData_t::cellflag>(b,i,j,k);
        if (flag.isRegular()) {
            return {1, 0, 0};
        } else if (flag.isSingleValued()) {
            return {0, 1, 0};
        } else {
            return {0, 0, 1};
        }
    });

    Long ncells[3] = {amrex::get<0>(r), amrex::get<1>(r), amrex::get<2>(r)};
    ParallelDescriptor::ReduceLongSum(ncells, 3);
    const Real volume = vfrac.sum(0) * dv;

    amrex::Print() << "  Level " << level
                   << " (dx = " << dx[0] << ", grids = " << boxArray().size() << "): "
                   << "regular/cut/covered = " << ncells[0] << "/" << ncells[1] << "/" << ncells[2]
                   << ", fluid volume = " << volume << "\n";
}

void
GeometryLevel::variableSetUp ()
{
    read_params();

    bool state_data_extrap = false;
    bool store_in_checkpoint = true;
    desc_lst.addDescriptor(State_Type,IndexType::TheCellType(),
                           StateDescriptor::Point,NUM_GROW,NUM_STATE,
                           &eb_mf_cell_cons_interp,state_data_extrap,store_in_checkpoint);

    Vector<BCRec>       bcs(NUM_STATE);
    Vector<std::string> name(NUM_STATE);
    BCRec bc;   // default: interior

    name[0] = "vfrac";     bcs[0] = bc;
    name[1] = "cell_type"; bcs[1] = bc;

    StateDescriptor::BndryFunc bndryfunc(geometry_bcfill);
    bndryfunc.setRunOnGPU(true);

    desc_lst.setComponent(State_Type, 0, name, bcs, bndryfunc);

    num_state_data_types = desc_lst.size();

    StateDescriptor::setBndryFuncThreadSafety(true);
}

void
GeometryLevel::variableCleanUp ()
{
}

void
GeometryLevel::read_params ()
{
    ParmParse pp("geometry");
    pp.query("refine_cutcells", refine_cutcells);

    std::vector<Real> lo, hi;
    if (pp.queryarr("refine_box_lo", lo) && int(lo.size()) == AMREX_SPACEDIM &&
        pp.queryarr("refine_box_hi", hi) && int(hi.size()) == AMREX_SPACEDIM)
    {
        refine_box_lo = RealVect(AMREX_D_DECL(lo[0], lo[1], lo[2]));
        refine_box_hi = RealVect(AMREX_D_DECL(hi[0], hi[1], hi[2]));
        has_refine_box = true;
        pp.query("refine_box_max_level", refine_box_max_lev);
    }
}

void
initialize_EB2 (const Geometry& geom, int required_level, int max_level)
{
    BL_PROFILE("initializeEB2");

    // Which mesh-SDF / BVH backend determines the cell types:
    //   geometry.stl_backend = amrex      (default) AMReX's own STL reader + BVH
    //   geometry.stl_backend = ebgeometry          EBGeometry TriMeshSDF (BVH)
    ParmParse pp("geometry");
    std::string backend = "amrex";
    pp.query("stl_backend", backend);

    if (backend == "ebgeometry") {
        ParmParse ppeb2("eb2");
        std::string stl_file;
        ppeb2.get("stl_file", stl_file);
        Real stl_scale = 1.0;
        ppeb2.query("stl_scale", stl_scale);
        Vector<Real> stl_center(AMREX_SPACEDIM, 0.0);
        ppeb2.queryarr("stl_center", stl_center);
        initialize_EB2_ebgeometry(geom, required_level, max_level,
                                  stl_file, stl_scale, stl_center);
    } else if (backend == "amrex") {
        // The eb2.* ParmParse parameters select the geometry (stl, sphere, ...).
        // Build the index space for the finest level (level 0 of EB2) and the
        // coarser levels.  For thin STL geometries, coarsening the fine EB flags
        // can be ambiguous, so rebuild the coarser levels from the implicit
        // function instead of coarsening them.
        EB2::Build(geom, required_level, max_level, 4,
                   /*build_coarse_level_by_coarsening=*/false);
    } else {
        amrex::Abort("geometry.stl_backend must be 'amrex' or 'ebgeometry'");
    }
}

void
geometry_bcfill (Box const& /*bx*/, FArrayBox& /*data*/,
                 int /*dcomp*/, int /*numcomp*/,
                 Geometry const& /*geom*/, Real /*time*/,
                 const Vector<BCRec>& /*bcr*/, int /*bcomp*/,
                 int /*scomp*/)
{
}
