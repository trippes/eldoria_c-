#pragma once
#include "eldoria/resources/natural_resources.hpp"
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include <memory>
namespace eldoria::resources
{
inline constexpr std::size_t natural_resource_snapshot_chunk_bytes = 16U * 1024U * 1024U;
inline constexpr std::size_t natural_resource_snapshot_max_chunks = 31U;
inline constexpr std::string_view natural_resource_snapshot_manifest_id =
    "eldoria.resources.v1.manifest";
[[nodiscard]] std::vector<std::unique_ptr<simulation::persistence::SnapshotParticipant>>
create_natural_resource_snapshot_participants(
    const NaturalResourceWorld &, std::size_t chunk_bytes = natural_resource_snapshot_chunk_bytes);
void register_natural_resource_snapshot_factories(
    simulation::persistence::SnapshotParticipantRegistry &);
[[nodiscard]] core::Result<NaturalResourceWorld>
assemble_natural_resource_snapshot(const simulation::persistence::RestoredParticipants &);
} // namespace eldoria::resources