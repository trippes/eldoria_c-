#pragma once
#include "eldoria/core/time/world_tick.hpp"
#include "eldoria/simulation/deterministic_event_order.hpp"
#include "eldoria/simulation/action_system_persistence.hpp"
#include "eldoria/simulation/persistence/persistence_error.hpp"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#ifndef ELDORIA_VERSION
#define ELDORIA_VERSION "unknown"
#endif
namespace eldoria::simulation::persistence {
inline constexpr std::uint32_t format_version=1, schema_version=1, protocol_version=1;
inline constexpr std::size_t maximum_save_size=512U*1024U*1024U, maximum_string_size=1024U*1024U, maximum_payload_size=16U*1024U*1024U, maximum_records=100000U;
struct RuntimeState final { core::time::WorldTick pending_ticks{0}; std::uint64_t fractional_tick_numerator{0}; bool paused{false}; bool faulted{false}; std::string fault_message; };
struct EventState final { std::uint64_t id{0}; EventOrderKey order{}; std::string event_type; std::uint32_t payload_schema_version{1}; std::vector<std::byte> payload; };
struct RngState final { std::string stream_id; std::string algorithm_version; std::uint64_t state{0}; std::uint64_t increment{1}; };
struct ParticipantState final { std::string participant_id; std::uint32_t schema_version{1}; bool required{true}; std::vector<std::byte> payload; };
struct SaveGame final {
 std::uint32_t schema{schema_version}, protocol{protocol_version};
 std::string producer_version{ELDORIA_VERSION};
 std::string calendar_definition_id; std::uint32_t calendar_definition_version{1};
 core::time::WorldTick world_tick{0}; std::uint64_t calendar_year{1};
 std::uint8_t month{1},day{1},hour{0},minute{0},second{0},tick_in_second{0};
 RuntimeState runtime;
 ActionSystemSnapshot actions;
 bool scheduler_has_committed_tick{false}; core::time::WorldTick scheduler_last_committed_tick{0};
 std::uint64_t scheduler_next_event_id{1}; bool scheduler_event_ids_exhausted{false};
 std::uint64_t scheduler_next_sequence{0}; bool scheduler_sequences_exhausted{false};
 std::vector<EventState> pending_events; std::vector<RngState> rng_streams; std::vector<ParticipantState> participants;
};
void validate_save_game(const SaveGame&);
[[nodiscard]] std::vector<std::byte> encode(const SaveGame&);
[[nodiscard]] SaveGame decode(const std::vector<std::byte>&);
void write_atomic(const std::filesystem::path&,const SaveGame&);
[[nodiscard]] SaveGame read_file(const std::filesystem::path&);
struct SaveGameReadResult final { std::optional<SaveGame> save; PersistenceStatus status; };
[[nodiscard]] SaveGameReadResult try_read_file(const std::filesystem::path&) noexcept;
[[nodiscard]] PersistenceStatus try_write_atomic(const std::filesystem::path&,const SaveGame&) noexcept;
}