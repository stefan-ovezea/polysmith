// ── Face-based sketch plane provenance ────────────────────────────
//
// A sketch placed on a body face stores "<body>:face:<index>" and the
// refresh walk re-resolves that index directly — a topology change that
// shifts face indices silently re-binds the sketch to a different face.
// `SketchFeatureParameters::face_fingerprint` captures the face's plane
// (origin + unit normal) at placement time; these helpers re-resolve the
// face by that fingerprint before the index, mirroring the CAM face
// resolver's 95% ambiguity rule.

namespace {

inline constexpr double kFaceOriginMaxDistance = 5.0;
inline constexpr double kFaceNormalMaxAngle = 0.2618;  // 15 degrees
inline constexpr double kFaceScoreThreshold = 0.7;

// "The same plane", not "a plane that looks similar". Several faces legitimately
// share one plane - a STEP import writes each coplanar patch as its own PLANE
// entity at the same placement, and a boolean splits a face into coplanar
// pieces - and a sketch depends on the PLANE, so any of them is an exact
// binding. Without this split the 95 % rule below called every such sketch
// ambiguous and the badge could not be cleared, not even by redefinition.
// 1e-4 rad is ~0.006deg (0.03 mm across 300 mm) and 1 um of offset: far below
// anything a user can act on, far above rebuild noise.
inline constexpr double kExactNormalAngle = 1.0e-4;
inline constexpr double kExactPlaneDistance = 1.0e-3;

struct FaceProvenanceResolution {
  int index = -1;     // 0-based resolved index into the live face map
  bool ambiguous = false;
  bool missing = false;
};

struct FaceCandidate {
  int index = -1;
  double score = 0.0;
  bool exact = false;
};

FaceProvenanceResolution resolve_face_fingerprint(
    const SketchFeatureParameters::FaceFingerprint& fingerprint,
    const TopoDS_Shape& body_shape,
    int preferred_index = -1) {
  FaceProvenanceResolution result;
  if (body_shape.IsNull() || !fingerprint.valid) {
    result.missing = true;
    return result;
  }

  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> face_map;
  TopExp::MapShapes(body_shape, TopAbs_FACE, face_map);

  std::vector<FaceCandidate> candidates;
  for (int i = 1; i <= face_map.Extent(); ++i) {
    const TopoDS_Face face = TopoDS::Face(face_map(i));
    if (face.IsNull()) {
      continue;
    }
    const std::optional<PlaneFrame> frame = frame_from_planar_face(face);
    if (!frame.has_value()) {
      continue;
    }

    const double dx = frame->origin_x - fingerprint.origin_x;
    const double dy = frame->origin_y - fingerprint.origin_y;
    const double dz = frame->origin_z - fingerprint.origin_z;
    const double origin_distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    const double origin_score =
        std::max(0.0, 1.0 - origin_distance / kFaceOriginMaxDistance);

    const double dot = frame->normal_x * fingerprint.normal_x +
                       frame->normal_y * fingerprint.normal_y +
                       frame->normal_z * fingerprint.normal_z;
    const double clamped = std::max(-1.0, std::min(1.0, dot));
    const double angle = std::acos(clamped);
    const double normal_score =
        1.0 - std::min(1.0, angle / kFaceNormalMaxAngle);

    // Perpendicular distance to the fingerprint's plane: an in-plane offset is
    // not a different plane, so coplanar faces stay exact however far apart
    // their own plane origins sit.
    const double plane_distance =
        std::abs(dx * fingerprint.normal_x + dy * fingerprint.normal_y +
                 dz * fingerprint.normal_z);
    const bool exact =
        angle <= kExactNormalAngle && plane_distance <= kExactPlaneDistance;

    const double score = 0.5 * origin_score + 0.5 * normal_score;
    if (score >= kFaceScoreThreshold || exact) {
      candidates.push_back(FaceCandidate{.index = i - 1,
                                         .score = score,
                                         .exact = exact});
    }
  }

  std::vector<FaceCandidate> exact;
  std::vector<FaceCandidate> fuzzy;
  for (const FaceCandidate& candidate : candidates) {
    (candidate.exact ? exact : fuzzy).push_back(candidate);
  }

  // An exact match is never ambiguous. Keep the binding the sketch already had
  // when it is still exact, so a rebuild does not rewrite a face id for no
  // reason; otherwise take the best-scoring exact face.
  if (!exact.empty()) {
    const auto preferred =
        std::find_if(exact.begin(), exact.end(), [&](const FaceCandidate& c) {
          return c.index == preferred_index;
        });
    if (preferred != exact.end()) {
      result.index = preferred->index;
      return result;
    }
    const auto best =
        std::max_element(exact.begin(), exact.end(),
                         [](const FaceCandidate& a, const FaceCandidate& b) {
                           return a.score < b.score;
                         });
    result.index = best->index;
    return result;
  }

  if (fuzzy.empty()) {
    result.missing = true;
    return result;
  }

  std::sort(fuzzy.begin(), fuzzy.end(),
            [](const FaceCandidate& a, const FaceCandidate& b) {
              return a.score > b.score;
            });

  result.index = fuzzy[0].index;
  if (fuzzy.size() > 1 && fuzzy[1].score >= fuzzy[0].score * 0.95) {
    result.ambiguous = true;
  }
  return result;
}

}  // namespace
