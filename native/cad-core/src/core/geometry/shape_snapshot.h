#pragma once

#include <cstddef>
#include <sstream>
#include <stdexcept>
#include <string>

#include <BRepTools.hxx>
#include <Standard_Failure.hxx>
#include <TopoDS_Shape.hxx>
#include <zlib.h>

namespace polysmith::core {
namespace snapshot_detail {

// Stored form of a B-rep snapshot: "PSBR1:<raw byte count>:<base64 deflate>".
//
// Snapshots used to be the raw BRepTools ASCII text, and a converted mesh body
// is the worst case for that: test.polysmith's single `mesh_to_body` snapshot
// was 36.95 MB of ASCII — 96.7 % of a 38 MB project file, copied into every
// undo state and parsed by BRepTools::Read on every compile. Deflate takes the
// text to 10.98 MB (measured, level 1) and base64 to 14.6 MB stored, so the
// project file drops to roughly 16.6 MB. The base64 step is not optional: a
// JSON string has to be valid UTF-8, which raw deflate output is not.
//
// The count is in the header so inflate needs no streaming loop. Files written
// before this container existed still hold plain ASCII; the magic makes the two
// forms unambiguous, and `decode` passes anything without it straight through.
inline constexpr const char* kContainerMagic = "PSBR1:";
// zlib's level 1 (Z_BEST_SPEED): the ratio is within 15 % of level 9 on this
// data and saving stays interactive (1.2 s -> 0.3 s on 35 MB).
inline constexpr int kCompressionLevel = 1;
// A snapshot this large is a corrupt header, not a document.
inline constexpr std::size_t kMaxDecodedBytes = std::size_t{2} << 30;

inline const char* base64_alphabet() {
  return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

inline std::string base64_encode(const std::string& bytes) {
  const char* alphabet = base64_alphabet();
  // A byte must go through `unsigned char`: `static_cast<unsigned>(char)`
  // sign-extends every byte >= 0x80 to 0xFFFFFFxx, and OR-ing that into the
  // 24-bit group corrupted the whole quartet (deflate output is mostly >= 0x80,
  // so every snapshot was unreadable).
  const auto byte = [](char value) {
    return static_cast<unsigned>(static_cast<unsigned char>(value));
  };
  std::string out;
  out.reserve(((bytes.size() + 2) / 3) * 4);
  std::size_t index = 0;
  while (index + 3 <= bytes.size()) {
    const auto chunk = (byte(bytes[index]) << 16) |
                       (byte(bytes[index + 1]) << 8) | byte(bytes[index + 2]);
    out.push_back(alphabet[(chunk >> 18) & 0x3f]);
    out.push_back(alphabet[(chunk >> 12) & 0x3f]);
    out.push_back(alphabet[(chunk >> 6) & 0x3f]);
    out.push_back(alphabet[chunk & 0x3f]);
    index += 3;
  }
  const std::size_t rest = bytes.size() - index;
  if (rest == 1) {
    const auto chunk = byte(bytes[index]) << 16;
    out.push_back(alphabet[(chunk >> 18) & 0x3f]);
    out.push_back(alphabet[(chunk >> 12) & 0x3f]);
    out.append("==");
  } else if (rest == 2) {
    const auto chunk = (byte(bytes[index]) << 16) | (byte(bytes[index + 1]) << 8);
    out.push_back(alphabet[(chunk >> 18) & 0x3f]);
    out.push_back(alphabet[(chunk >> 12) & 0x3f]);
    out.push_back(alphabet[(chunk >> 6) & 0x3f]);
    out.push_back('=');
  }
  return out;
}

// Empty when `text` is not valid base64 (padding only at the end, no stray
// characters) — the caller treats that as a corrupt snapshot.
inline std::string base64_decode(const std::string& text) {
  auto value_of = [](char character) -> int {
    if (character >= 'A' && character <= 'Z') return character - 'A';
    if (character >= 'a' && character <= 'z') return character - 'a' + 26;
    if (character >= '0' && character <= '9') return character - '0' + 52;
    if (character == '+') return 62;
    if (character == '/') return 63;
    return -1;
  };
  if (text.size() % 4 != 0) {
    return {};
  }
  std::string out;
  out.reserve((text.size() / 4) * 3);
  for (std::size_t index = 0; index < text.size(); index += 4) {
    const bool last = index + 4 == text.size();
    const int c0 = value_of(text[index]);
    const int c1 = value_of(text[index + 1]);
    const bool pad2 = text[index + 2] == '=';
    const bool pad3 = text[index + 3] == '=';
    // Padding is only legal in the final quantum, and only in these shapes.
    if (c0 < 0 || c1 < 0 || (!last && (pad2 || pad3)) ||
        (pad2 && !pad3)) {
      return {};
    }
    const int c2 = pad2 ? 0 : value_of(text[index + 2]);
    const int c3 = pad3 ? 0 : value_of(text[index + 3]);
    if (c2 < 0 || c3 < 0) {
      return {};
    }
    const auto chunk = (static_cast<unsigned>(c0) << 18) |
                       (static_cast<unsigned>(c1) << 12) |
                       (static_cast<unsigned>(c2) << 6) |
                       static_cast<unsigned>(c3);
    out.push_back(static_cast<char>((chunk >> 16) & 0xff));
    if (!pad2) {
      out.push_back(static_cast<char>((chunk >> 8) & 0xff));
    }
    if (!pad3) {
      out.push_back(static_cast<char>(chunk & 0xff));
    }
  }
  return out;
}

// Deflate + base64. Falls back to the plain text when zlib refuses (an
// uncompressed snapshot is always readable — see `decode`).
inline std::string encode(const std::string& brep_text) {
  if (brep_text.empty()) {
    return brep_text;
  }
  uLongf capacity = compressBound(static_cast<uLong>(brep_text.size()));
  std::string packed(static_cast<std::size_t>(capacity), '\0');
  const int status =
      compress2(reinterpret_cast<Bytef*>(packed.data()), &capacity,
                reinterpret_cast<const Bytef*>(brep_text.data()),
                static_cast<uLong>(brep_text.size()), kCompressionLevel);
  if (status != Z_OK) {
    return brep_text;
  }
  packed.resize(static_cast<std::size_t>(capacity));
  return std::string(kContainerMagic) + std::to_string(brep_text.size()) + ":" +
         base64_encode(packed);
}

// The raw BRepTools text for a stored snapshot. Returns `stored` unchanged when
// it carries no container magic (a file saved before the container), and an
// empty string when a container is corrupt.
inline std::string decode(const std::string& stored) {
  if (stored.rfind(kContainerMagic, 0) != 0) {
    return stored;
  }
  const std::size_t header = std::string(kContainerMagic).size();
  const std::size_t colon = stored.find(':', header);
  if (colon == std::string::npos || colon == header) {
    return {};
  }
  std::size_t expected = 0;
  for (std::size_t index = header; index < colon; ++index) {
    const char digit = stored[index];
    if (digit < '0' || digit > '9') {
      return {};
    }
    expected = expected * 10 + static_cast<std::size_t>(digit - '0');
    if (expected > kMaxDecodedBytes) {
      return {};
    }
  }
  if (expected == 0) {
    return {};
  }
  const std::string packed = base64_decode(stored.substr(colon + 1));
  if (packed.empty()) {
    return {};
  }
  std::string text(expected, '\0');
  uLongf size = static_cast<uLongf>(expected);
  const int status = uncompress(reinterpret_cast<Bytef*>(text.data()), &size,
                                reinterpret_cast<const Bytef*>(packed.data()),
                                static_cast<uLong>(packed.size()));
  if (status != Z_OK || size != static_cast<uLongf>(expected)) {
    return {};
  }
  return text;
}

}  // namespace snapshot_detail

// Serializes a B-rep shape into its self-contained snapshot string (used for
// persisted import / body-copy features). Lives in core/geometry/ so the
// document layer stays OCCT-free.
inline std::string serialize_shape_snapshot(const TopoDS_Shape& shape) {
  std::ostringstream stream;
  try {
    BRepTools::Write(shape, stream);
  } catch (const Standard_Failure&) {
    throw std::runtime_error("Could not serialize copied body shape");
  } catch (const std::exception& e) {
    throw std::runtime_error(std::string("OCCT serialization error: ") + e.what());
  }
  return snapshot_detail::encode(stream.str());
}

// The BRepTools text of a stored snapshot, decompressing the container form and
// passing a pre-container (plain ASCII) snapshot through. Empty when corrupt.
inline std::string shape_snapshot_text(const std::string& stored) {
  return snapshot_detail::decode(stored);
}

// The container form of a stored snapshot: a container snapshot is returned as
// it is, a pre-container (plain ASCII) one is compressed. Called when a document
// is loaded, so a file saved before the container both shrinks on its next save
// and stops paying the ASCII size in this session's undo snapshots.
inline std::string shape_snapshot_upgrade(const std::string& stored) {
  if (stored.empty() ||
      stored.rfind(snapshot_detail::kContainerMagic, 0) == 0) {
    return stored;
  }
  return snapshot_detail::encode(stored);
}

}  // namespace polysmith::core
