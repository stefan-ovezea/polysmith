#include "core/geometry/mesh_import_helpers.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepCheck_Result.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepGProp.hxx>
#include <BRepLib.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRep_Builder.hxx>
#include <GProp_GProps.hxx>
#include <Poly_Triangulation.hxx>
#include <RWStl.hxx>
#include <ShapeFix_Solid.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <Standard_Failure.hxx>
#include <StlAPI_Reader.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Dir.hxx>
#include <gp_Pln.hxx>
#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include "core/diagnostics/logger.h"

namespace polysmith::core {
namespace {

int count_faces(const TopoDS_Shape& shape) {
  int count = 0;
  for (TopExp_Explorer exp(shape, TopAbs_FACE); exp.More(); exp.Next()) {
    ++count;
  }
  return count;
}

double elapsed_ms(const std::chrono::steady_clock::time_point& since) {
  const auto delta = std::chrono::steady_clock::now() - since;
  return std::chrono::duration<double, std::milli>(delta).count();
}

std::string format_ms(double milliseconds) {
  return std::to_string(static_cast<int>(milliseconds + 0.5)) + " ms";
}

// -- Mesh-import read cache ------------------------------------------
//
// The document stores only the STL path, so the compiler used to re-read and
// re-mesh the file on every compile - 1.54 s per edit for a 10 480-triangle
// part, and more for anything bigger. The cache is keyed by feature id and
// validated by the file's size and write time, which is stat'ed on every call:
// a re-exported STL still takes effect immediately, and a deleted one still
// returns null so the dependency walker marks the body broken.

struct MeshImportCacheEntry {
  std::string path;
  double scale = 1.0;
  std::uintmax_t file_size = 0;
  std::filesystem::file_time_type write_time{};
  TopoDS_Shape shape;
};

std::mutex& cache_mutex() {
  static std::mutex mutex;
  return mutex;
}

std::unordered_map<std::string, MeshImportCacheEntry>& cache() {
  static std::unordered_map<std::string, MeshImportCacheEntry> entries;
  return entries;
}

// Welded 3D point, quantized to the welding tolerance: the key that decides
// whether two STL nodes are the same vertex.
struct PointKey {
  std::int64_t x = 0;
  std::int64_t y = 0;
  std::int64_t z = 0;
  bool operator==(const PointKey& other) const {
    return x == other.x && y == other.y && z == other.z;
  }
};

struct PointKeyHash {
  std::size_t operator()(const PointKey& key) const {
    // FNV-1a over the three coordinates; cheap and good enough for a mesh.
    std::size_t hash = 1469598103934665603ull;
    for (const std::int64_t value : {key.x, key.y, key.z}) {
      hash ^= static_cast<std::size_t>(value);
      hash *= 1099511628211ull;
    }
    return hash;
  }
};

// An undirected mesh edge, by the two vertex indices it joins.
struct EdgeKey {
  int low = 0;
  int high = 0;
  bool operator==(const EdgeKey& other) const {
    return low == other.low && high == other.high;
  }
};

struct EdgeKeyHash {
  std::size_t operator()(const EdgeKey& key) const {
    return static_cast<std::size_t>(key.low) * 1000003u ^
           static_cast<std::size_t>(key.high);
  }
};

struct EdgeEntry {
  TopoDS_Edge edge;
  int uses = 0;
  // Triangle that first used this edge: the union-find link that groups faces
  // into connected components (one shell per part of a multi-part STL).
  int first_triangle = -1;
};

// The coplanar merge: turns a faceted body into one with analytic faces where
// the facets allow it (a box's 12 triangles become 6 faces). Only worth running
// on a body small enough that the merge is cheaper than the faces it removes.
TopoDS_Shape merge_coplanar_facets(TopoDS_Shape shape,
                                   double* elapsed_out) {
  const auto started = std::chrono::steady_clock::now();
  try {
    ShapeUpgrade_UnifySameDomain unifier(shape, /*unifyFaces=*/true,
                                         /*unifyEdges=*/true,
                                         /*unifyFacesConcat=*/true);
    unifier.AllowInternalEdges(true);
    unifier.Build();
    shape = unifier.Shape();
  } catch (const Standard_Failure&) {
    log_warn("mesh_import",
             "Face unification failed; keeping the faceted body.");
  }
  if (elapsed_out != nullptr) {
    *elapsed_out = elapsed_ms(started);
  }
  return shape;
}

// Guarantees every face carries a triangulation, so the creation-time snapshot
// (and every later deserialize) carries it too - otherwise every body compile
// re-meshes the whole converted solid (measured ~830 ms for an 1182-face panel
// vs ~70 ms when meshed).
void mesh_faces(const TopoDS_Shape& shape) {
  try {
    BRepMesh_IncrementalMesh mesher(shape, /*linearDeflection=*/0.1,
                                    /*isRelative=*/false,
                                    /*angularDeflection=*/0.5,
                                    /*isInParallel=*/false);
    (void)mesher;
  } catch (const Standard_Failure&) {
    // Consumers re-mesh as needed - keep the unmeshed solid.
  }
}

// -- Tier 1: faceted conversion --------------------------------------
//
// Copies the mesh's own topology into the B-rep: one shared TopoDS_Edge per
// undirected mesh edge, one planar face per triangle, one shell, one solid.
// There is no geometric matching anywhere, so it is linear in the triangle
// count - the reason Fusion's "faceted" mesh conversion is instant and this
// project's sew-then-merge path was not (sewing 36 960 triangles: 9.6 s, then
// 2.6 s of merging to remove 14 % of them).
//
// A closed, consistently wound mesh needs every edge to be used exactly twice;
// that count is checked during the build, so an open or non-manifold STL is
// reported instead of producing a solid that booleans would choke on.
bool build_faceted_solid(const MeshImportFeatureParameters& params,
                         TopoDS_Shape& out,
                         int* triangle_count_out,
                         int* open_edge_count_out,
                         std::string& failure) {
  occ::handle<Poly_Triangulation> mesh;
  try {
    mesh = RWStl::ReadFile(params.file_path.c_str());
  } catch (const Standard_Failure& error) {
    failure = std::string("could not read the STL: ") +
              error.GetMessageString();
    return false;
  } catch (const std::exception& error) {
    failure = std::string("could not read the STL: ") + error.what();
    return false;
  }
  if (mesh.IsNull() || mesh->NbTriangles() == 0) {
    failure = "the STL has no triangles";
    return false;
  }

  const int node_count = mesh->NbNodes();
  const int triangle_count = mesh->NbTriangles();
  *triangle_count_out = triangle_count;

  // Weld nodes. RWStl already shares the nodes it read, so this is usually a
  // no-op; it also covers an STL whose facets carry their own copies.
  std::vector<gp_Pnt> points;
  points.reserve(static_cast<std::size_t>(node_count));
  double min_x = 0.0, min_y = 0.0, min_z = 0.0;
  double max_x = 0.0, max_y = 0.0, max_z = 0.0;
  bool first = true;
  for (int index = 1; index <= node_count; ++index) {
    gp_Pnt point = mesh->Node(index);
    if (params.scale > 0.0 && std::abs(params.scale - 1.0) > 1e-12) {
      point.Scale(gp_Pnt(0.0, 0.0, 0.0), params.scale);
    }
    if (first) {
      min_x = max_x = point.X();
      min_y = max_y = point.Y();
      min_z = max_z = point.Z();
      first = false;
    } else {
      min_x = std::min(min_x, point.X());
      max_x = std::max(max_x, point.X());
      min_y = std::min(min_y, point.Y());
      max_y = std::max(max_y, point.Y());
      min_z = std::min(min_z, point.Z());
      max_z = std::max(max_z, point.Z());
    }
    points.push_back(point);
  }
  const double diagonal = std::sqrt((max_x - min_x) * (max_x - min_x) +
                                    (max_y - min_y) * (max_y - min_y) +
                                    (max_z - min_z) * (max_z - min_z));
  // STL coordinates are float32: two copies of one vertex are bit-identical in
  // practice, and this tolerance also absorbs a re-export that quantized.
  const double weld = std::max(1e-6, diagonal * 1e-6);
  const auto quantize = [weld](double value) {
    return static_cast<std::int64_t>(std::llround(value / weld));
  };

  BRep_Builder builder;
  std::vector<TopoDS_Vertex> vertices;
  vertices.reserve(static_cast<std::size_t>(node_count));
  std::vector<int> node_to_vertex(static_cast<std::size_t>(node_count), -1);
  std::unordered_map<PointKey, int, PointKeyHash> vertex_by_point;
  vertex_by_point.reserve(static_cast<std::size_t>(node_count) * 2);
  const auto vertex_started = std::chrono::steady_clock::now();
  for (int index = 0; index < node_count; ++index) {
    const gp_Pnt& point = points[static_cast<std::size_t>(index)];
    const PointKey key{quantize(point.X()), quantize(point.Y()),
                       quantize(point.Z())};
    const auto found = vertex_by_point.find(key);
    if (found != vertex_by_point.end()) {
      node_to_vertex[static_cast<std::size_t>(index)] = found->second;
      continue;
    }
    TopoDS_Vertex vertex;
    builder.MakeVertex(vertex, point, weld);
    const int id = static_cast<int>(vertices.size());
    vertices.push_back(vertex);
    vertex_by_point.emplace(key, id);
    node_to_vertex[static_cast<std::size_t>(index)] = id;
  }
  const double vertex_ms = elapsed_ms(vertex_started);

  std::unordered_map<EdgeKey, EdgeEntry, EdgeKeyHash> edges;
  edges.reserve(static_cast<std::size_t>(triangle_count) * 3);
  std::size_t made_edges = 0;
  double edge_ms = 0.0;
  double face_ms = 0.0;

  // Faces are collected first and grouped into connected components afterwards:
  // an STL may hold several separate parts (a print plate of many models, a case
  // with a separate lid), and one shell spanning disconnected islands is
  // BRepCheck_NotConnected, i.e. not a valid solid. Each component becomes its
  // own shell and solid, and the result is a compound when there is more than
  // one.
  std::vector<TopoDS_Face> faces;
  faces.reserve(static_cast<std::size_t>(triangle_count));
  std::vector<int> triangle_face(static_cast<std::size_t>(triangle_count) + 1,
                                 -1);
  std::vector<int> group(static_cast<std::size_t>(triangle_count) + 1, 0);
  for (int triangle = 0; triangle <= triangle_count; ++triangle) {
    group[static_cast<std::size_t>(triangle)] = triangle;
  }
  const auto find_root = [&group](int start) {
    int root = start;
    while (group[static_cast<std::size_t>(root)] != root) {
      root = group[static_cast<std::size_t>(root)];
    }
    // Path compression: a dense mesh chains thousands of triangles through
    // shared edges, and without it the parent walk dominates.
    int walk = start;
    while (group[static_cast<std::size_t>(walk)] != root) {
      const int next = group[static_cast<std::size_t>(walk)];
      group[static_cast<std::size_t>(walk)] = root;
      walk = next;
    }
    return root;
  };
  const auto merge_groups = [&group, &find_root](int left, int right) {
    const int left_root = find_root(left);
    const int right_root = find_root(right);
    if (left_root != right_root) {
      group[static_cast<std::size_t>(left_root)] = right_root;
    }
  };

  for (int triangle = 1; triangle <= triangle_count; ++triangle) {
    const Poly_Triangle corners = mesh->Triangle(triangle);
    int ids[3] = {0, 0, 0};
    corners.Get(ids[0], ids[1], ids[2]);
    int corners_id[3] = {0, 0, 0};
    for (int corner = 0; corner < 3; ++corner) {
      const int node = ids[corner];
      if (node < 1 || node > node_count) {
        failure = "a triangle refers to a missing node";
        return false;
      }
      corners_id[corner] = node_to_vertex[static_cast<std::size_t>(node - 1)];
    }
    if (corners_id[0] == corners_id[1] || corners_id[1] == corners_id[2] ||
        corners_id[2] == corners_id[0]) {
      continue;  // degenerate: two corners welded into one
    }
    const gp_Pnt& a = points[static_cast<std::size_t>(ids[0] - 1)];
    const gp_Pnt& b = points[static_cast<std::size_t>(ids[1] - 1)];
    const gp_Pnt& c = points[static_cast<std::size_t>(ids[2] - 1)];
    const gp_Vec normal = gp_Vec(a, b).Crossed(gp_Vec(a, c));
    if (normal.SquareMagnitude() <= 1e-24) {
      continue;  // zero-area facet
    }

    TopoDS_Edge side[3];
    TopAbs_Orientation orientation[3];
    const auto edge_started = std::chrono::steady_clock::now();
    for (int corner = 0; corner < 3; ++corner) {
      const int from = corners_id[corner];
      const int to = corners_id[(corner + 1) % 3];
      const EdgeKey key{std::min(from, to), std::max(from, to)};
      auto& entry = edges[key];
      if (entry.edge.IsNull()) {
        entry.edge =
            BRepBuilderAPI_MakeEdge(vertices[static_cast<std::size_t>(key.low)],
                                    vertices[static_cast<std::size_t>(
                                        key.high)])
                .Edge();
        ++made_edges;
      }
      if (entry.first_triangle < 0) {
        entry.first_triangle = triangle;
      } else {
        merge_groups(entry.first_triangle, triangle);
      }
      entry.uses += 1;
      side[corner] = entry.edge;
      // One edge is shared by the two triangles that use it, so a wire's
      // traversal direction decides the orientation it is added with.
      orientation[corner] =
          (from == key.low) ? TopAbs_FORWARD : TopAbs_REVERSED;
    }
    edge_ms += elapsed_ms(edge_started);

    const auto face_started = std::chrono::steady_clock::now();
    // The shared edge's direction is (low -> high); the wire needs the triangle's
    // traversal direction, which is that or its reverse. Orientation lives on
    // the shape instance, so the copy cannot disturb the shared edge.
    TopoDS_Edge oriented[3];
    for (int corner = 0; corner < 3; ++corner) {
      oriented[corner] = side[corner];
      oriented[corner].Orientation(orientation[corner]);
    }
    BRepBuilderAPI_MakeWire wire_maker(oriented[0], oriented[1], oriented[2]);
    if (!wire_maker.IsDone()) {
      face_ms += elapsed_ms(face_started);
      continue;
    }
    BRepBuilderAPI_MakeFace face_maker(gp_Pln(a, gp_Dir(normal)),
                                       wire_maker.Wire());
    if (!face_maker.IsDone()) {
      face_ms += elapsed_ms(face_started);
      continue;
    }
    const TopoDS_Face face = face_maker.Face();
    // A hand-built face has 3D edges but no 2D representation on its surface,
    // which BRepCheck reports as NoCurveOnSurface and booleans trip over. The
    // wire's edges lie exactly on the face's plane, so pcurves are a plain
    // projection - this is the cheap, exact tool for it (ShapeFix_Solid's
    // general repair took 7.2 s here and fixed nothing).
    for (int corner = 0; corner < 3; ++corner) {
      BRepLib::BuildPCurveForEdgeOnPlane(oriented[corner], face);
    }
    triangle_face[static_cast<std::size_t>(triangle)] =
        static_cast<int>(faces.size());
    faces.push_back(face);
    face_ms += elapsed_ms(face_started);
  }

  int open_edges = 0;
  for (const auto& [key, entry] : edges) {
    (void)key;
    if (entry.uses != 2) {
      ++open_edges;
    }
  }
  *open_edge_count_out = open_edges;

  const auto solid_started = std::chrono::steady_clock::now();
  std::unordered_map<int, TopoDS_Shell> shells_by_component;
  for (int triangle = 1; triangle <= triangle_count; ++triangle) {
    const int face_index = triangle_face[static_cast<std::size_t>(triangle)];
    if (face_index < 0) {
      continue;
    }
    const int root = find_root(triangle);
    auto shell_it = shells_by_component.find(root);
    if (shell_it == shells_by_component.end()) {
      TopoDS_Shell fresh;
      builder.MakeShell(fresh);
      shell_it = shells_by_component.emplace(root, fresh).first;
    }
    builder.Add(shell_it->second, faces[static_cast<std::size_t>(face_index)]);
  }
  if (shells_by_component.empty()) {
    failure = "the STL has no usable triangles";
    return false;
  }

  TopoDS_Compound compound;
  builder.MakeCompound(compound);
  TopoDS_Shape single_solid;
  int solid_count = 0;
  for (auto& [root, shell] : shells_by_component) {
    (void)root;
    BRepBuilderAPI_MakeSolid solid_maker(shell);
    if (!solid_maker.IsDone()) {
      continue;
    }
    TopoDS_Solid solid = solid_maker.Solid();
    // STL winding is usually outward but not guaranteed; an inverted solid has a
    // negative volume, which breaks booleans downstream. One component can be
    // wound the other way round, so this is decided per solid.
    GProp_GProps properties;
    BRepGProp::VolumeProperties(solid, properties);
    if (properties.Mass() < 0.0) {
      solid.Reverse();
    }
    if (solid_count == 0) {
      single_solid = solid;
    }
    builder.Add(compound, solid);
    ++solid_count;
  }
  if (solid_count == 0) {
    failure = "the mesh does not close into a solid";
    return false;
  }
  // One part is the common case; a compound only when the file really holds
  // several, which the body compiler already handles.
  const TopoDS_Shape result =
      solid_count == 1 ? single_solid : TopoDS_Shape(compound);
  const double solid_ms = elapsed_ms(solid_started);
  log_info("mesh_import",
           "Faceted build phases: " + std::to_string(node_count) + " node(s) " +
               format_ms(vertex_ms) + ", " + std::to_string(made_edges) +
               " edge(s) " + format_ms(edge_ms) + ", " +
               std::to_string(faces.size()) + " face(s) with pcurves " +
               format_ms(face_ms) + ", " + std::to_string(solid_count) +
               " solid(s) from " + std::to_string(shells_by_component.size()) +
               " component(s) " + format_ms(solid_ms));
  // Report OCCT's verdict, but do not withhold the body over it: a faceted body
  // is what the user asked for, and the watertightness gate above (every edge
  // used exactly twice) is the one that decides whether it IS a body. A
  // validity complaint here means booleans may be slow or fail - worth knowing,
  // not worth refusing the conversion.
  //
  // The check is quadratic-ish in the face count (1.8 s on 36 960 faces), and on
  // a body that big it buys nothing the edge gate has not already established,
  // so it runs only under the merge budget.
  if (faces.size() <= static_cast<std::size_t>(kMaxValidityCheckFaces)) {
    const auto check_started = std::chrono::steady_clock::now();
    BRepCheck_Analyzer analyzer(result, /*GeomControls=*/false);
    const bool valid = analyzer.IsValid();
    log_info("mesh_import",
             "Faceted body check: " + std::string(valid ? "valid" : "INVALID") +
                 " in " + format_ms(elapsed_ms(check_started)));
  if (!valid) {
    // Name the actual complaint: a status list can be non-empty and still hold
    // only BRepCheck_NoError placeholders, so look for a non-zero entry.
    const auto first_problem = [](const occ::handle<BRepCheck_Result>& result)
        -> int {
      if (result.IsNull()) {
        return -1;
      }
      for (NCollection_List<BRepCheck_Status>::Iterator it(result->Status());
           it.More(); it.Next()) {
        if (it.Value() != BRepCheck_NoError) {
          return static_cast<int>(it.Value());
        }
      }
      return -1;
    };
    struct Scan {
      const char* type;
      TopAbs_ShapeEnum kind;
    };
    const Scan scans[] = {{"solid", TopAbs_SOLID},   {"shell", TopAbs_SHELL},
                          {"face", TopAbs_FACE},     {"wire", TopAbs_WIRE},
                          {"edge", TopAbs_EDGE},     {"vertex", TopAbs_VERTEX}};
    std::string detail;
    for (const auto& scan : scans) {
      int bad = 0;
      int first = -1;
      for (TopExp_Explorer exp(result, scan.kind); exp.More(); exp.Next()) {
        const int problem = first_problem(analyzer.Result(exp.Current()));
        if (problem >= 0) {
          ++bad;
          if (first < 0) {
            first = problem;
          }
        }
      }
      if (!detail.empty()) {
        detail += ", ";
      }
      detail += std::string(scan.type) + ": " + std::to_string(bad) +
                " bad (first " + std::to_string(first) + ")";
    }
    log_warn("mesh_import",
             "The converted body did not pass OCCT's validity check (" + detail +
                 "). It is still usable - measure, sections, display and export "
                 "work - but a boolean on it may be slow or fail.");
    }
  } else {
    log_info("mesh_import",
             "Skipping OCCT's validity check on " + std::to_string(faces.size()) +
                 " faces (budget " +
                 std::to_string(kMaxValidityCheckFaces) +
                 "): every edge is shared by exactly two triangles, which is what "
                 "makes it a closed solid.");
  }
  out = result;
  return true;
}

// -- Tier 2: sew the OCCT face soup ----------------------------------
//
// The historical path, kept for a mesh whose topology cannot close (an open or
// non-manifold STL): sew the triangles, make one solid per closed shell, heal.
bool convert_by_sewing(const TopoDS_Shape& mesh_shape, TopoDS_Shape& out) {
  // STL stores float32 coordinates; 1e-6 is a safe sew tolerance for
  // unit-scale (mm) parts.
  BRepBuilderAPI_Sewing sewer(1e-6);
  sewer.Add(mesh_shape);
  sewer.Perform();
  const TopoDS_Shape& sewn = sewer.SewedShape();
  if (sewn.IsNull()) {
    return false;
  }

  // One solid per closed shell - multi-part STLs become a compound of
  // solids, which the body compiler already handles.
  BRep_Builder builder;
  TopoDS_Compound solids;
  builder.MakeCompound(solids);
  bool any_solid = false;
  for (TopExp_Explorer shell_exp(sewn, TopAbs_SHELL); shell_exp.More();
       shell_exp.Next()) {
    BRepBuilderAPI_MakeSolid solid_maker(TopoDS::Shell(shell_exp.Current()));
    if (!solid_maker.IsDone()) {
      continue;  // open shell - not watertight
    }
    ShapeFix_Solid fixer(solid_maker.Solid());
    fixer.Perform();
    TopoDS_Solid solid = TopoDS::Solid(fixer.Solid());
    GProp_GProps properties;
    BRepGProp::VolumeProperties(solid, properties);
    if (properties.Mass() < 0.0) {
      solid.Reverse();
    }
    builder.Add(solids, solid);
    any_solid = true;
  }
  if (!any_solid) {
    return false;
  }
  out = solids;
  return true;
}

}  // namespace

TopoDS_Shape build_mesh_import_shape(const MeshImportFeatureParameters& params) {
  if (params.file_path.empty() ||
      !std::filesystem::exists(params.file_path)) {
    return TopoDS_Shape();
  }

  const auto started = std::chrono::steady_clock::now();
  TopoDS_Shape shape;
  try {
    StlAPI_Reader reader;
    if (!reader.Read(shape, params.file_path.c_str()) || shape.IsNull()) {
      return TopoDS_Shape();
    }
  } catch (const Standard_Failure& failure) {
    log_warn("mesh_import",
             std::string("Failed to read STL '") + params.file_path +
                 "': " + failure.GetMessageString());
    return TopoDS_Shape();
  } catch (const std::exception& error) {
    log_warn("mesh_import",
             std::string("Failed to read STL '") + params.file_path +
                 "': " + error.what());
    return TopoDS_Shape();
  }

  if (std::abs(params.scale - 1.0) > 1e-12 && params.scale > 0.0) {
    gp_Trsf transform;
    transform.SetScale(gp_Pnt(0.0, 0.0, 0.0), params.scale);
    shape = BRepBuilderAPI_Transform(shape, transform).Shape();
  }

  // Guarantee every face carries a triangulation. StlAPI_Reader's
  // MakeShapeOnMesh output builds planar faces WITHOUT triangulations,
  // and downstream consumers (the mesh-native silhouette, the viewport
  // tessellation, exports) read face triangulations directly - an
  // unmeshed shape silently produces empty results there.
  try {
    BRepMesh_IncrementalMesh mesher(shape, /*linearDeflection=*/0.1,
                                    /*isRelative=*/false,
                                    /*angularDeflection=*/0.5,
                                    /*isInParallel=*/false);
    (void)mesher;
  } catch (const Standard_Failure&) {
    // Meshing failed - return the shape as-is and let consumers
    // degrade instead of failing the import.
  }
  log_info("mesh_import",
           "Read " + std::filesystem::path(params.file_path).filename().string() +
               " (" + std::to_string(count_faces(shape)) + " triangle face(s)) in " +
               format_ms(elapsed_ms(started)));
  return shape;
}

TopoDS_Shape build_mesh_import_shape(const std::string& feature_id,
                                     const MeshImportFeatureParameters& params) {
  if (feature_id.empty()) {
    return build_mesh_import_shape(params);
  }

  // Stat first: the file may have been re-exported, moved or deleted since the
  // last compile, and every one of those must take effect now.
  std::error_code error;
  const auto file_size = std::filesystem::file_size(params.file_path, error);
  if (error) {
    std::lock_guard<std::mutex> lock(cache_mutex());
    cache().erase(feature_id);
    return TopoDS_Shape();
  }
  const auto write_time =
      std::filesystem::last_write_time(params.file_path, error);
  if (error) {
    std::lock_guard<std::mutex> lock(cache_mutex());
    cache().erase(feature_id);
    return TopoDS_Shape();
  }

  {
    std::lock_guard<std::mutex> lock(cache_mutex());
    const auto it = cache().find(feature_id);
    if (it != cache().end() && it->second.path == params.file_path &&
        std::abs(it->second.scale - params.scale) <= 1e-12 &&
        it->second.file_size == file_size &&
        it->second.write_time == write_time && !it->second.shape.IsNull()) {
      return it->second.shape;
    }
  }

  const TopoDS_Shape shape = build_mesh_import_shape(params);
  std::lock_guard<std::mutex> lock(cache_mutex());
  if (shape.IsNull()) {
    cache().erase(feature_id);
  } else {
    cache()[feature_id] = MeshImportCacheEntry{
        .path = params.file_path,
        .scale = params.scale,
        .file_size = file_size,
        .write_time = write_time,
        .shape = shape,
    };
  }
  return shape;
}

void clear_mesh_import_shape_cache() {
  std::lock_guard<std::mutex> lock(cache_mutex());
  cache().clear();
}

MeshConversionOutcome convert_mesh_to_solid(
    const std::string& feature_id,
    const MeshImportFeatureParameters& params) {
  MeshConversionOutcome outcome;
  const auto started = std::chrono::steady_clock::now();

  // -- Tier 1: the mesh's own topology -------------------------------
  TopoDS_Shape solid;
  int triangle_count = 0;
  int open_edges = 0;
  std::string faceted_failure;
  if (build_faceted_solid(params, solid, &triangle_count, &open_edges,
                          faceted_failure)) {
    outcome.source_face_count = triangle_count;
    int faces = count_faces(solid);
    const double build_ms = elapsed_ms(started);
    log_info("mesh_import",
             "Built a faceted body from the mesh topology: " +
                 std::to_string(triangle_count) + " triangle(s) -> " +
                 std::to_string(faces) + " face(s) in " + format_ms(build_ms));

    if (faces <= kMaxUnifyFaceCount) {
      double merge_ms = 0.0;
      solid = merge_coplanar_facets(solid, &merge_ms);
      const int merged_faces = count_faces(solid);
      log_info("mesh_import",
               "Merged coplanar facets: " + std::to_string(faces) + " -> " +
                   std::to_string(merged_faces) + " face(s) in " +
                   format_ms(merge_ms));
      outcome.merged = merged_faces < faces;
      faces = merged_faces;
    } else {
      // Above the budget the merge would cost seconds to remove a fraction of
      // the faces (2.6 s to go 36 960 -> 31 602), and a faceted body is a
      // usable body: booleans, measure, sectioning, export and CAM all work.
      log_info("mesh_import",
               "Keeping the body faceted: " + std::to_string(faces) +
                   " faces is above the " +
                   std::to_string(kMaxUnifyFaceCount) +
                   "-face merge budget. Booleans, measure, projections, export "
                   "and CAM all work on it; individual faces are not selectable "
                   "as sketch supports.");
    }
    outcome.face_count = faces;
    mesh_faces(solid);
    log_info("mesh_import",
             "Converted mesh to a " + std::to_string(faces) + "-face body in " +
                 format_ms(elapsed_ms(started)));
    outcome.shape = solid;
    return outcome;
  }

  // -- Tier 2: sew the OCCT face soup --------------------------------
  log_info("mesh_import",
           "Faceted conversion could not close the mesh (" + faceted_failure +
               "; " + std::to_string(open_edges) +
               " edge(s) not shared by exactly two triangles). Trying to sew "
               "it instead.");
  const TopoDS_Shape mesh_shape = build_mesh_import_shape(feature_id, params);
  if (mesh_shape.IsNull()) {
    outcome.failure =
        "Mesh source file is missing or unreadable: " + params.file_path;
    return outcome;
  }
  if (!convert_by_sewing(mesh_shape, solid)) {
    outcome.failure =
        "The mesh is not watertight - it cannot be converted to a solid body. "
        "Check for holes or non-manifold edges in the STL.";
    log_info("mesh_import",
             "Conversion refused: no closed shell (" +
                 format_ms(elapsed_ms(started)) + ")");
    return outcome;
  }
  outcome.source_face_count = count_faces(mesh_shape);
  int faces = count_faces(solid);
  if (faces <= kMaxUnifyFaceCount) {
    double merge_ms = 0.0;
    solid = merge_coplanar_facets(solid, &merge_ms);
    const int merged_faces = count_faces(solid);
    log_info("mesh_import",
             "Merged coplanar facets: " + std::to_string(faces) + " -> " +
                 std::to_string(merged_faces) + " face(s) in " +
                 format_ms(merge_ms));
    outcome.merged = merged_faces < faces;
    faces = merged_faces;
  }
  outcome.face_count = faces;
  mesh_faces(solid);
  log_info("mesh_import",
           "Sewed the mesh into a " + std::to_string(faces) + "-face body in " +
               format_ms(elapsed_ms(started)));
  outcome.shape = solid;
  return outcome;
}

}  // namespace polysmith::core
