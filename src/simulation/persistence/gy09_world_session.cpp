#include "eldoria/simulation/persistence/gy09_world_session.hpp"
#include "eldoria/simulation/persistence/regional_lifecycle_participant.hpp"
#include "eldoria/simulation/regional_event_ledger.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace eldoria::simulation::persistence
{
namespace
{

constexpr std::string_view gy09_participant_id{"eldoria.gy09.context"};
constexpr std::uint32_t gy09_participant_schema{2};
constexpr std::size_t gy09_payload_size{7U * sizeof(std::uint64_t)};

void append_u64(std::vector<std::byte> &output, std::uint64_t value)
{
    for (std::size_t index = 0; index < sizeof(value); ++index)
    {
        const auto byte = static_cast<std::uint8_t>(value >> (index * 8U));
        output.push_back(static_cast<std::byte>(byte));
    }
}

std::uint64_t read_u64(std::span<const std::byte> input, std::size_t offset)
{
    if (offset > input.size() || input.size() - offset < sizeof(std::uint64_t))
    {
        throw std::invalid_argument{"GY-09 participant payload is truncated"};
    }

    std::uint64_t value{0};
    for (std::size_t index = 0; index < sizeof(value); ++index)
    {
        value |= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(input[offset + index]))
                 << (index * 8U);
    }
    return value;
}

std::array<std::uint64_t, 7> context_identity(const Gy09WorldContext &context)
{
    return {context.world_id().value,
            context.composition_fingerprint(),
            context.association()->canonical_hash,
            context.macro_geography()->content_hash(),
            context.climate_biomes()->content_hash,
            ecology::species_catalog_hash(*context.species_catalog()),
            context.resource_catalog_hash()};
}

std::vector<std::byte> encode_context_identity(const Gy09WorldContext &context)
{
    std::vector<std::byte> payload;
    payload.reserve(gy09_payload_size);
    for (const auto value : context_identity(context))
    {
        append_u64(payload, value);
    }
    return payload;
}

class Gy09ContextParticipant final : public SnapshotParticipant
{
  public:
    explicit Gy09ContextParticipant(std::shared_ptr<const Gy09WorldContext> context)
        : context_{std::move(context)}
    {
    }

    [[nodiscard]] std::string_view participant_id() const noexcept override
    {
        return gy09_participant_id;
    }

    [[nodiscard]] std::uint32_t schema_version() const noexcept override
    {
        return gy09_participant_schema;
    }

    [[nodiscard]] std::vector<std::byte> capture_state() const override
    {
        return encode_context_identity(*context_);
    }

    [[nodiscard]] const std::shared_ptr<const Gy09WorldContext> &context() const noexcept
    {
        return context_;
    }

  private:
    std::shared_ptr<const Gy09WorldContext> context_;
};

void validate_context_payload(const Gy09WorldContext &context, std::uint32_t schema_version,
                              std::span<const std::byte> payload)
{
    if (schema_version != gy09_participant_schema || payload.size() != gy09_payload_size)
    {
        throw PersistenceException(PersistenceErrorCode::incompatible_content,
                                   "GY-09 participant schema or payload size is incompatible");
    }

    const auto expected = context_identity(context);
    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        if (read_u64(payload, index * sizeof(std::uint64_t)) != expected[index])
        {
            throw PersistenceException(
                PersistenceErrorCode::incompatible_content,
                "GY-09 composition fingerprint or upstream artifact identity mismatch");
        }
    }
}

bool has_required_context_participant(const SaveGame &save)
{
    std::size_t count{0};
    for (const auto &participant : save.participants)
    {
        if (participant.participant_id == gy09_participant_id)
        {
            ++count;
            if (!participant.required)
            {
                return false;
            }
        }
    }
    return count == 1;
}

} // namespace

Gy09WorldSession::Gy09WorldSession(std::unique_ptr<WorldSession> session,
                                   std::shared_ptr<const Gy09WorldContext> context)
    : session_{std::move(session)}, context_{std::move(context)}
{
}

core::Result<std::unique_ptr<Gy09WorldSession>>
Gy09WorldSession::create(std::unique_ptr<WorldSession> session,
                         std::shared_ptr<const Gy09WorldContext> context)
{
    if (!session || !context)
    {
        return core::Result<std::unique_ptr<Gy09WorldSession>>::failure(
            {core::ErrorCode::invalid_argument,
             "GY-09 session composition requires a session and context"});
    }

    if (context->simulation_world().get() != &session->world().definition())
    {
        return core::Result<std::unique_ptr<Gy09WorldSession>>::failure(
            {core::ErrorCode::invalid_argument,
             "GY-09 context uses a different simulation WorldDefinition instance"});
    }

    const auto existing = std::find_if(
        session->participants_.begin(), session->participants_.end(), [](const auto &participant)
        { return participant && participant->participant_id() == gy09_participant_id; });

    if (existing != session->participants_.end())
    {
        const auto *restored = dynamic_cast<const Gy09ContextParticipant *>(existing->get());
        if (restored == nullptr ||
            restored->context()->composition_fingerprint() != context->composition_fingerprint())
        {
            return core::Result<std::unique_ptr<Gy09WorldSession>>::failure(
                {core::ErrorCode::invalid_state,
                 "Existing GY-09 participant does not match the supplied context"});
        }
    }
    else
    {
        session->participants_.push_back(std::make_unique<Gy09ContextParticipant>(context));
    }

    auto composition = std::unique_ptr<Gy09WorldSession>{
        new Gy09WorldSession{std::move(session), std::move(context)}};
    return core::Result<std::unique_ptr<Gy09WorldSession>>::success(std::move(composition));
}

SnapshotParticipantRegistry
Gy09WorldSession::participant_registry(std::shared_ptr<const Gy09WorldContext> context,
                                       SnapshotParticipantRegistry base)
{
    if (!context)
    {
        throw std::invalid_argument{"GY-09 participant registry requires a context"};
    }

    register_regional_lifecycle_factory(base);
    register_regional_event_ledger_factory(base);

    base.register_factory(std::string{gy09_participant_id},
                          [context = std::move(context)](std::uint32_t schema_version,
                                                         std::span<const std::byte> payload)
                          {
                              validate_context_payload(*context, schema_version, payload);
                              return std::make_unique<Gy09ContextParticipant>(context);
                          });
    return base;
}

SaveGame Gy09WorldSession::snapshot() const
{
    return session_->snapshot();
}

WorldSession *Gy09WorldSessionSlot::get() noexcept
{
    return active_ ? &active_->session() : nullptr;
}

const WorldSession *Gy09WorldSessionSlot::get() const noexcept
{
    return active_ ? &active_->session() : nullptr;
}

core::Result<bool> Gy09WorldSessionSlot::set(std::unique_ptr<WorldSession> session,
                                             std::shared_ptr<const Gy09WorldContext> context)
{
    auto candidate = Gy09WorldSession::create(std::move(session), std::move(context));
    if (!candidate)
    {
        return core::Result<bool>::failure(candidate.error());
    }

    auto next = std::move(candidate.value());
    active_.swap(next);
    return core::Result<bool>::success(true);
}

void Gy09WorldSessionSlot::save(const std::filesystem::path &path) const
{
    if (!active_)
    {
        throw std::logic_error{"No active GY-09 WorldSession to save"};
    }
    write_atomic(path, active_->snapshot());
}

PersistenceStatus Gy09WorldSessionSlot::try_save(const std::filesystem::path &path) const noexcept
{
    if (!active_)
    {
        return {PersistenceErrorCode::unsafe_boundary, "No active GY-09 WorldSession to save"};
    }
    try
    {
        return try_write_atomic(path, active_->snapshot());
    }
    catch (const std::exception &error)
    {
        return {PersistenceErrorCode::unsafe_boundary, error.what()};
    }
}

void Gy09WorldSessionSlot::load(const std::filesystem::path &path,
                                std::shared_ptr<const Gy09WorldContext> context,
                                EventHandlerRegistry handlers,
                                ActionDefinitionRegistry action_definitions,
                                core::time::MonotonicClock *monotonic_clock,
                                SnapshotParticipantRegistry participant_registry)
{
    if (!context)
    {
        throw std::invalid_argument{"GY-09 load requires a validated context"};
    }

    const auto decoded = read_file(path);
    if (!has_required_context_participant(decoded))
    {
        throw PersistenceException(
            PersistenceErrorCode::incompatible_content,
            "Save does not contain exactly one required GY-09 context participant");
    }

    auto registry =
        Gy09WorldSession::participant_registry(context, std::move(participant_registry));

    WorldSessionSlot staging;
    staging.load(path, context->simulation_world(), std::move(handlers),
                 std::move(action_definitions), monotonic_clock, std::move(registry));

    auto candidate = Gy09WorldSession::create(std::move(staging.active_), std::move(context));
    if (!candidate)
    {
        throw PersistenceException(PersistenceErrorCode::incompatible_content,
                                   candidate.error().message);
    }

    auto next = std::move(candidate.value());
    active_.swap(next);
}

PersistenceStatus Gy09WorldSessionSlot::try_load(
    const std::filesystem::path &path, std::shared_ptr<const Gy09WorldContext> context,
    EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
    core::time::MonotonicClock *monotonic_clock,
    SnapshotParticipantRegistry participant_registry) noexcept
{
    try
    {
        load(path, std::move(context), std::move(handlers), std::move(action_definitions),
             monotonic_clock, std::move(participant_registry));
        return {};
    }
    catch (const std::system_error &error)
    {
        return {PersistenceErrorCode::io_failure, error.what()};
    }
    catch (const PersistenceException &error)
    {
        return {error.code(), error.what()};
    }
    catch (const std::invalid_argument &error)
    {
        return {PersistenceErrorCode::invalid_save, error.what()};
    }
    catch (const std::logic_error &error)
    {
        return {PersistenceErrorCode::unsafe_boundary, error.what()};
    }
    catch (const std::exception &error)
    {
        return {PersistenceErrorCode::restore_failure, error.what()};
    }
}

} // namespace eldoria::simulation::persistence
