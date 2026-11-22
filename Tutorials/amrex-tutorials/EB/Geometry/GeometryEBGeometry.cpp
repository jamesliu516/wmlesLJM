#include <GeometryEBGeometry.H>

#include <AMReX_EB2.H>
#include <AMReX_EB2_IF_Base.H>
#include <AMReX_Print.H>

#ifdef GEOMETRY_USE_EBGEOMETRY

#include <EBGeometry.hpp>

namespace
{
using T    = amrex::Real;
using Vec3 = EBGeometry::Vec3T<T>;

// The library's default branching factor and triangle width.
using Mesh = EBGeometry::TriMeshSDF<T,
                                    EBGeometry::BVH::DefaultBranchingRatio<T>(),
                                    EBGeometry::TriangleSoA::DefaultWidth<T>()>;

// AMReX's implicit function around the EBGeometry signed distance.
// EBGeometry's value is negative inside the object and AMReX reads negative
// values as fluid, so the sign is flipped (the fluid is around the object).
//
// The mesh transform is the one AMReX uses for STL input,  p' = p * scale + shift,
// so a world point x maps back to p = (x - shift) / scale and the distance
// scales with `scale`.
class ShapeIF : public amrex::GPUable
{
public:
    ShapeIF (const Mesh& a_mesh, T a_scale, const Vec3& a_shift) noexcept
        : m_mesh(a_mesh), m_scale(a_scale), m_shift(a_shift)
    {}

    AMREX_GPU_HOST_DEVICE
    amrex::Real
    operator() (AMREX_D_DECL(amrex::Real x, amrex::Real y, amrex::Real z)) const noexcept
    {
        const Vec3 p {AMREX_D_DECL((x - m_shift[0]) / m_scale,
                                   (y - m_shift[1]) / m_scale,
                                   (z - m_shift[2]) / m_scale)};
        return -m_scale * m_mesh.signedDistance(p);
    }

    amrex::Real
    operator() (const amrex::RealArray& p) const noexcept
    {
        return this->operator()(AMREX_D_DECL(p[0], p[1], p[2]));
    }

private:
    Mesh m_mesh;
    T    m_scale;
    Vec3 m_shift;
};

// The EB2 index space keeps a copy of the implicit function, which in turn
// refers to the mesh's memory pool, so both must outlive the index space.
EBGeometry::Pool&
meshPool ()
{
    static EBGeometry::Pool pool(EBGeometry::hostMemoryResource());
    return pool;
}

const Mesh&
readMesh (const std::string& fname)
{
    static Mesh mesh = EBGeometry::Parser::readIntoTriMeshSDF<T>(fname, meshPool());
    return mesh;
}
} // namespace

void
initialize_EB2_ebgeometry (const amrex::Geometry& geom,
                           int required_level,
                           int max_level,
                           const std::string& stl_file,
                           amrex::Real stl_scale,
                           const amrex::Vector<amrex::Real>& stl_center)
{
    BL_PROFILE("initialize_EB2_ebgeometry");

    amrex::Print() << "EB2: using the EBGeometry TriMeshSDF (BVH) backend for "
                   << stl_file << "\n";

    const Mesh& mesh = readMesh(stl_file);
    const Vec3  shift {AMREX_D_DECL(stl_center[0], stl_center[1], stl_center[2])};

    ShapeIF iface(mesh, stl_scale, shift);
    // Thin STL bodies can make the fine-to-coarse EB flag coarsening ambiguous,
    // so rebuild the coarser levels from the implicit function instead.
    amrex::EB2::Build(amrex::EB2::makeShop(iface), geom, required_level, max_level, 4,
                      /*build_coarse_level_by_coarsening=*/false);
}

#else // GEOMETRY_USE_EBGEOMETRY

void
initialize_EB2_ebgeometry (const amrex::Geometry& /*geom*/,
                           int /*required_level*/,
                           int /*max_level*/,
                           const std::string& /*stl_file*/,
                           amrex::Real /*stl_scale*/,
                           const amrex::Vector<amrex::Real>& /*stl_center*/)
{
    amrex::Abort("geometry.stl_backend = ebgeometry requested, but this build was "
                 "compiled without EBGeometry (set -DGEOMETRY_EBGEOMETRY_DIR to the "
                 "EBGeometry source tree and rebuild).");
}

#endif // GEOMETRY_USE_EBGEOMETRY
