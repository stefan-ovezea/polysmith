// A cut whose cylinder has exactly the radius of an existing bore, coaxial with
// it, on a body that has material across the bore.
//
// Regression for wiki/Implementation-Log.md, 2026-12-02, "OPEN DEFECT": on
// projects/test.polysmith the two-sided cut returned the body unchanged. The
// cause was not the extent math and not the kernel: the tool for a two-sided
// extrude was built as two prisms fused at the sketch plane, which leaves the
// lateral surface with a doubled seam and the mid circle in its boundary wire,
// and OCCT's boolean then drops that tool against the body whose bore lies on
// the same cylinder. Building the two-sided extrude as one prism fixes it.
//
// The test cuts with the shape the extrude builder actually produces, so it
// fails on the two-prism construction and passes on the single-prism one.

#include <cmath>
#include <iostream>

#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepGProp.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Ax2.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "core/document/feature.h"
#include "core/geometry/feature_shape.h"

namespace {

using polysmith::core::ExtrudeFeatureParameters;
using polysmith::core::PlaneFrame;
using polysmith::core::build_extrude_shape;

int failures = 0;

void expect(bool condition, const std::string& message) {
  std::cout << (condition ? "  ok   " : "  FAIL ") << message << "\n";
  if (!condition) {
    ++failures;
  }
}

double volume_of(const TopoDS_Shape& shape) {
  if (shape.IsNull()) {
    return 0.0;
  }
  GProp_GProps properties;
  BRepGProp::VolumeProperties(shape, properties);
  return std::abs(properties.Mass());
}

// The bore radius the reported document carried, so the numbers are the ones in
// the log entry.
constexpr double kBoreRadius = 9.679324884978216;

// A plate with a through bore of radius `radius` on the Y axis, plus a web
// spanning the bore - the material the reported cut had to remove.
TopoDS_Shape make_bored_plate_with_web(double radius, double& plate_volume) {
  const TopoDS_Shape plate =
      BRepPrimAPI_MakeBox(gp_Pnt(-30.0, -10.0, -30.0), 60.0, 20.0, 60.0).Shape();
  const gp_Ax2 bore_axis(gp_Pnt(0.0, -20.0, 0.0), gp_Dir(0.0, 1.0, 0.0));
  const TopoDS_Shape bore =
      BRepPrimAPI_MakeCylinder(bore_axis, radius, 60.0).Shape();

  BRepAlgoAPI_Cut bore_cut(plate, bore);
  bore_cut.Build();
  const TopoDS_Shape bored = bore_cut.Shape();
  plate_volume = volume_of(bored);

  // The web sits across the bore at y = -19.5 .. -18.0 and reaches past the
  // bore wall, so it is welded into the plate.
  const TopoDS_Shape web =
      BRepPrimAPI_MakeBox(gp_Pnt(-radius - 2.0, -19.5, -radius - 2.0),
                          2.0 * radius + 4.0, 1.5, 2.0 * radius + 4.0)
          .Shape();
  BRepAlgoAPI_Fuse join(bored, web);
  join.Build();
  const TopoDS_Shape joined = join.Shape();
  return joined.IsNull() ? bored : joined;
}

// A two-sided circle extrude on the Y = 0 plane: the shape the compiler builds
// for the cut, built through the real builder rather than by hand.
ExtrudeFeatureParameters make_two_sided_cut(double radius, double side_distance) {
  ExtrudeFeatureParameters parameters{};
  parameters.profile_kind = "circle";
  parameters.profile_id = "profile-circle-1";
  parameters.profile_ids = {"profile-circle-1"};
  parameters.mode = "cut";
  parameters.operation = "cut";
  parameters.radius = radius;
  parameters.start_x = 0.0;
  parameters.start_y = 0.0;
  parameters.depth = side_distance;
  parameters.extent_mode = "two_sides";

  PlaneFrame frame{};
  frame.origin_x = 0.0;
  frame.origin_y = 0.0;
  frame.origin_z = 0.0;
  frame.x_axis_x = 1.0;
  frame.x_axis_y = 0.0;
  frame.x_axis_z = 0.0;
  frame.y_axis_x = 0.0;
  frame.y_axis_y = 0.0;
  frame.y_axis_z = 1.0;
  frame.normal_x = 0.0;
  frame.normal_y = 1.0;
  frame.normal_z = 0.0;
  parameters.plane_frame = frame;

  parameters.side1.distance = side_distance;
  parameters.side1.extent_type = "distance";
  parameters.side2 = parameters.side1;
  return parameters;
}

}  // namespace

int main() {
  std::cout << "two-sided cut against a coincident bore\n";

  double plate_volume = 0.0;
  const TopoDS_Shape target = make_bored_plate_with_web(kBoreRadius, plate_volume);
  std::cout << "  target volume (plate with bore): " << plate_volume << " mm3\n";

  // Two-sided 20/20 on the plane y = 0: the tool spans y = -20 .. +20, which
  // reaches the web at y = -19.5 .. -18.0 and the bore.
  const auto parameters = make_two_sided_cut(kBoreRadius, 20.0);
  const TopoDS_Shape tool = build_extrude_shape(parameters);
  std::cout << "  tool volume: " << volume_of(tool) << " mm3\n";

  const double before = volume_of(target);
  BRepAlgoAPI_Cut cut(target, tool);
  cut.Build();
  const double after = volume_of(cut.Shape());
  const double removed = before - after;

  // What the tool must take: the disc it passes through the web, 1.5 mm thick.
  const double web_disc = M_PI * kBoreRadius * kBoreRadius * 1.5;
  std::cout << "  cut: IsDone=" << (cut.IsDone() ? 1 : 0) << " removed=" << removed
            << " mm3 (the web disc is " << web_disc << " mm3)\n";

  expect(cut.IsDone(), "the boolean reports success");
  expect(std::abs(removed - web_disc) < 0.01 * web_disc,
         "a two-sided cut through a coincident bore removes the material in "
         "its path");

  // The construction that made the cut fail: two prisms fused at the sketch
  // plane leave the mid circle in the tool's boundary wire. A two-sided extrude
  // is one prism, so no edge of the tool may lie in the sketch plane (y = 0).
  int edges_in_plane = 0;
  for (TopExp_Explorer explorer(tool, TopAbs_EDGE); explorer.More();
       explorer.Next()) {
    const TopoDS_Edge& edge = TopoDS::Edge(explorer.Current());
    TopExp_Explorer vertices(edge, TopAbs_VERTEX);
    int count = 0;
    bool all_in_plane = true;
    for (; vertices.More(); vertices.Next(), ++count) {
      const gp_Pnt point = BRep_Tool::Pnt(TopoDS::Vertex(vertices.Current()));
      if (std::abs(point.Y()) > 1.0e-6) {
        all_in_plane = false;
      }
    }
    // Two distinct vertices both on the plane: a seam at the sketch plane.
    if (count >= 2 && all_in_plane) {
      ++edges_in_plane;
    }
  }
  expect(edges_in_plane == 0,
         "a two-sided extrude is one prism: no edge lies in the sketch plane "
         "(found " +
             std::to_string(edges_in_plane) + ")");

  std::cout << (failures == 0 ? "\nPASS\n" : "\nFAILURES\n");
  return failures == 0 ? 0 : 1;
}
