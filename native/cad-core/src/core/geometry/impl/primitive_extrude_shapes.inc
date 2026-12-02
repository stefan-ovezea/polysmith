TopoDS_Shape build_box_shape(const BoxFeatureParameters& parameters) {
  const TopoDS_Shape shape =
      BRepPrimAPI_MakeBox(parameters.width, parameters.height, parameters.depth)
          .Shape();
  if (shape.IsNull()) {
    throw std::runtime_error("Failed to build box shape");
  }
  return shape;
}

TopoDS_Shape build_cylinder_shape(const CylinderFeatureParameters& parameters) {
  const gp_Ax2 axis(gp_Pnt(0.0, 0.0, 0.0),
                    gp_Dir(0.0, 0.0, 1.0));
  const TopoDS_Shape shape =
      BRepPrimAPI_MakeCylinder(axis, parameters.radius, parameters.height).Shape();
  if (shape.IsNull()) {
    throw std::runtime_error("Failed to build cylinder shape");
  }
  return shape;
}

TopoDS_Shape build_extrude_shape(const ExtrudeFeatureParameters& parameters) {
  // An emptied extrude (every profile deselected) carries no geometry — return
  // a null shape so the body compiler skips it.  The open-chain thin extrude
  // also has an empty profile_ids list but is driven by open_entity_ids, so
  // keep building it.
  if (parameters.profile_ids.empty() &&
      parameters.profile_kind != "open_chain") {
    return TopoDS_Shape();
  }
  try {
    const bool symmetric = parameters.extent_mode == "symmetric";
    const double side1_sign = parameters.depth < 0.0 ? -1.0 : 1.0;

    // A symmetric or two-sided extrude is ONE prism spanning both sides of the
    // sketch plane. It used to be built as two prisms — one per side — fused at
    // the plane, which leaves the lateral surface with a doubled seam and the
    // mid circle in its boundary wire. OCCT's boolean then silently drops the
    // tool against a body whose face lies on that same cylinder: a cut whose
    // cylinder exactly matches an existing bore returned the body unchanged
    // (wiki/Implementation-Log.md, 2026-12-02, "OPEN DEFECT"), while a plainly
    // built cylinder of the same radius cut the same body correctly.
    //
    // Fusing is still needed when the two sides are not one straight prism: a
    // taper flips with the side, and a per-side start offset means the sides no
    // longer meet at the sketch plane.
    const auto& side2 = parameters.side2.value_or(parameters.side1);
    // Symmetric with a start offset: away from the plane, leaving a clearance
    // gap (true, and what a design saved before the flag keeps), or the whole
    // prism moved by the offset (explicitly false, SolidCraft's default).
    const bool symmetric_gap =
        !symmetric || parameters.symmetric_offset.value_or(true);
    const bool sides_are_one_prism =
        parameters.side1.taper_angle_degrees == 0.0 &&
        side2.taper_angle_degrees == 0.0 &&
        (symmetric && !symmetric_gap
             ? true  // one prism, shifted as a whole below
             : parameters.side1.start_offset == 0.0 &&
                   side2.start_offset == 0.0);

    if ((symmetric || parameters.extent_mode == "two_sides") &&
        sides_are_one_prism) {
      const double distance_1 =
          resolved_side_distance(parameters, parameters.side1, symmetric);
      const double distance_2 =
          resolved_side_distance(parameters, side2, symmetric);
      ExtrudeFeatureParameters whole_parameters =
          make_polygon_source(parameters);
      // One prism of the combined length, then pushed back by side 2 so it
      // spans side 2 below the plane and side 1 above it.
      whole_parameters.depth = side1_sign * (distance_1 + distance_2);
      whole_parameters.extent_mode = "one_side";
      whole_parameters.side1 = parameters.side1;
      whole_parameters.side2 = std::nullopt;
      const TopoDS_Shape whole = build_single_depth_extrude(whole_parameters);
      if (!whole.IsNull()) {
        // A symmetric whole-prism shift moves the prism by the side's offset as
        // well; the gap case never reaches here with an offset.
        const double shift =
            symmetric && !symmetric_gap ? parameters.side1.start_offset : 0.0;
        return translate_shape(
            whole, extrusion_vector(parameters,
                                    -side1_sign * distance_2 +
                                        side1_sign * shift));
      }
    }

    TopoDS_Shape shape =
        build_extrude_side(parameters, parameters.side1, side1_sign, symmetric);

    if (parameters.extent_mode == "symmetric") {
      shape = fuse_shapes(
          shape,
          build_extrude_side(parameters,
                             parameters.side2.value_or(parameters.side1),
                             -side1_sign,
                             true));
    } else if (parameters.extent_mode == "two_sides") {
      shape = fuse_shapes(
          shape,
          build_extrude_side(parameters,
                             parameters.side2.value_or(parameters.side1),
                             -side1_sign,
                             false));
    }

    if (shape.IsNull()) {
      throw std::runtime_error("Failed to build extrude shape");
    }
    return shape;
  } catch (const Standard_Failure&) {
    throw std::runtime_error(
        "Extrude preview failed. Adjust the extent, taper, or source profile.");
  } catch (const std::exception& e) {
    throw std::runtime_error(
        std::string("Extrude preview failed (OCCT): ") + e.what());
  }
}
