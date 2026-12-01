#pragma once
#include "eldoria/simulation/persistence/save_game.hpp"
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string_view>
namespace eldoria::simulation::persistence {
class SnapshotParticipant {
public:
 virtual ~SnapshotParticipant()=default;
 [[nodiscard]] virtual std::string_view participant_id() const noexcept=0;
 [[nodiscard]] virtual std::uint32_t schema_version() const noexcept=0;
 [[nodiscard]] virtual std::vector<std::byte> capture_state() const=0;
};
struct RestoredParticipants final {
 std::vector<std::unique_ptr<SnapshotParticipant>> active;
 std::vector<ParticipantState> opaque_optional;
};
/// Registry factories create isolated staging participants; no callback or object pointer is serialized.
class SnapshotParticipantRegistry final {
public:
 using Factory=std::function<std::unique_ptr<SnapshotParticipant>(
  std::uint32_t,std::span<const std::byte>)>;
 void register_factory(std::string participant_id,Factory factory);
 [[nodiscard]] RestoredParticipants restore(const std::vector<ParticipantState>&) const;
 [[nodiscard]] std::vector<ParticipantState> capture(
  const std::vector<std::unique_ptr<SnapshotParticipant>>&) const;
private: std::map<std::string,Factory,std::less<>> factories_;
};
} // namespace eldoria::simulation::persistence
