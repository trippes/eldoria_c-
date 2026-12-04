#pragma once
#include "eldoria/ecology/ecology_state.hpp"
#include "eldoria/simulation/persistence/snapshot_participant.hpp"
#include <memory>
namespace eldoria::simulation::persistence
{
inline constexpr std::size_t ecology_snapshot_chunk_bytes = 7U * 1024U * 1024U;
inline constexpr std::size_t ecology_snapshot_max_chunks = 64U;
struct RestoredEcologySnapshot final
{
    ecology::SpeciesCatalog species_catalog;
    ecology::EcologyState state;
};
[[nodiscard]] std::vector<std::unique_ptr<SnapshotParticipant>>
create_ecology_snapshot_participants(const ecology::SpeciesCatalog &, const ecology::EcologyState &,
                                     std::size_t chunk_bytes = ecology_snapshot_chunk_bytes);
void register_ecology_snapshot_factories(SnapshotParticipantRegistry &);
[[nodiscard]] RestoredEcologySnapshot assemble_ecology_snapshot(const RestoredParticipants &);
} // namespace eldoria::simulation::persistence
