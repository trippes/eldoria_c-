#pragma once

#include "eldoria/core/strong_id.hpp"

namespace eldoria::world
{

struct WorldIdTag final {};
struct ContinentIdTag final {};
struct GeographicRegionIdTag final {};
struct LocalAreaIdTag final {};
struct ChunkIdTag final {};

using WorldId = core::StrongId<WorldIdTag>;
using ContinentId = core::StrongId<ContinentIdTag>;
using GeographicRegionId = core::StrongId<GeographicRegionIdTag>;
using LocalAreaId = core::StrongId<LocalAreaIdTag>;
using ChunkId = core::StrongId<ChunkIdTag>;

} // namespace eldoria::world
