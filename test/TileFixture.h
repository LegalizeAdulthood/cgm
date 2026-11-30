#pragma once

#include <cgm/cgm.h>

#include <utility>

namespace cgm_test
{
inline cgm::TileArrayDefinition singleCellTileArray()
{
    return {cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 1, 1.0, 0, 1}, {1, 1, 1.0, 0, 1}};
}

inline cgm::TilePayload singleCellTilePayload(bool runs, cgm::TileBitstream bits)
{
    const cgm::TileCompression method = runs ? cgm::TileCompression::RunLength : cgm::TileCompression::Bitmap;
    cgm::StructuredDataRecord parameters;
    if (runs)
        parameters.members.push_back({cgm::SdrType::Integer, {std::int64_t{1}}});
    return {method, 0, std::move(parameters), std::move(bits)};
}
}
