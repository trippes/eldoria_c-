#include "eldoria/simulation/persistence/world_session.hpp"
#include <stdexcept>
namespace eldoria::simulation::persistence
{
WorldSession::WorldSession(std::shared_ptr<const WorldDefinition> definition, const SaveGame &save,
                           EventHandlerRegistry handlers,
                           ActionDefinitionRegistry action_definitions,
                           core::time::MonotonicClock *monotonic_clock,
                           SnapshotParticipantRegistry participant_registry)
    : world_{WorldInstance::restore(std::move(definition),
                                    WorldCalendarEpoch{0, save.calendar_year, save.month, save.day,
                                                       save.hour, save.minute, save.second,
                                                       save.tick_in_second},
                                    save.world_tick)},
      handlers_{std::move(handlers)}, action_definitions_{std::move(action_definitions)},
      participant_registry_{std::move(participant_registry)}
{
    const auto &calendar = world_->definition().calendar_definition();
    if (calendar.id != save.calendar_definition_id ||
        calendar.version != save.calendar_definition_version)
        throw PersistenceException(
            PersistenceErrorCode::incompatible_content,
            "Save calendar definition does not match the requested WorldDefinition");
    if ((save.world_tick == 0 && save.scheduler_has_committed_tick) ||
        (save.world_tick != 0 && (!save.scheduler_has_committed_tick ||
                                  save.scheduler_last_committed_tick != save.world_tick)))
        throw std::invalid_argument("World and scheduler committed ticks are inconsistent");
    SimulationSchedulerSnapshot scheduler_state;
    scheduler_state.next_event_id = save.scheduler_next_event_id;
    scheduler_state.event_ids_exhausted = save.scheduler_event_ids_exhausted;
    scheduler_state.next_sequence = save.scheduler_next_sequence;
    scheduler_state.sequences_exhausted = save.scheduler_sequences_exhausted;
    scheduler_state.has_committed_tick = save.scheduler_has_committed_tick;
    scheduler_state.last_committed_tick = save.scheduler_last_committed_tick;
    for (const auto &e : save.pending_events)
    {
        if (!handlers_.supports_schema(e.event_type, e.payload_schema_version))
            throw PersistenceException(
                PersistenceErrorCode::incompatible_content,
                "No compatible event handler registered for saved event type/schema: " +
                    e.event_type);
        scheduler_state.pending_events.push_back(
            {EventId{e.id}, e.order, e.event_type,
             EventPayload{e.payload_schema_version, e.payload}});
    }
    scheduler_.restore_snapshot(scheduler_state);
    rng_streams_.restore(save.rng_streams);
    auto restored_participants = participant_registry_.restore(save.participants);
    participants_ = std::move(restored_participants.active);
    opaque_optional_participants_ = std::move(restored_participants.opaque_optional);
    pipeline_ = std::make_unique<ActionSystemPipeline>(*world_, scheduler_, handlers_);
    ActionSystemPersistence::restore(pipeline_->actions(), save.actions, action_definitions_);
    if (monotonic_clock)
        runtime_ = std::make_unique<SimulationRuntime>(world_->world_clock(), *pipeline_,
                                                       *monotonic_clock);
    else
        runtime_ = std::make_unique<SimulationRuntime>(world_->world_clock(), *pipeline_);
    runtime_->restore_state({save.runtime.pending_ticks, save.runtime.fractional_tick_numerator,
                             save.runtime.paused, save.runtime.faulted,
                             save.runtime.fault_message});
}
std::unique_ptr<WorldSession>
WorldSession::restore(std::shared_ptr<const WorldDefinition> definition, const SaveGame &save,
                      EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
                      core::time::MonotonicClock *monotonic_clock,
                      SnapshotParticipantRegistry participant_registry)
{
    validate_save_game(save);
    return std::unique_ptr<WorldSession>{new WorldSession{
        std::move(definition), save, std::move(handlers), std::move(action_definitions),
        monotonic_clock, std::move(participant_registry)}};
}
core::Result<void>
WorldSession::register_snapshot_participant(std::unique_ptr<SnapshotParticipant> participant)
{
    if (!participant || participant->participant_id().empty() || participant->schema_version() == 0)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_argument,
             "Snapshot participant identity and schema are required"});
    if (world_->world_clock().now() != 0 || scheduler_.snapshot().has_committed_tick)
        return core::Result<void>::failure(
            {core::ErrorCode::invalid_state,
             "Snapshot participants can only be attached before the first committed tick"});
    const auto id = participant->participant_id();
    for (const auto &existing : participants_)
        if (existing && existing->participant_id() == id)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_argument, "Duplicate live snapshot participant ID"});
    for (const auto &opaque : opaque_optional_participants_)
        if (opaque.participant_id == id)
            return core::Result<void>::failure(
                {core::ErrorCode::invalid_state,
                 "Participant ID is retained as an opaque optional record"});
    participants_.push_back(std::move(participant));
    return core::Result<void>::success();
}
SnapshotParticipant *WorldSession::find_snapshot_participant(std::string_view id) noexcept
{
    for (auto &participant : participants_)
        if (participant && participant->participant_id() == id)
            return participant.get();
    return nullptr;
}
const SnapshotParticipant *
WorldSession::find_snapshot_participant(std::string_view id) const noexcept
{
    for (const auto &participant : participants_)
        if (participant && participant->participant_id() == id)
            return participant.get();
    return nullptr;
}
SaveGame WorldSession::snapshot() const
{
    SaveGame save;
    const auto &calendar = world_->definition().calendar_definition();
    save.calendar_definition_id = calendar.id;
    save.calendar_definition_version = calendar.version;
    save.world_tick = world_->world_clock().now();
    const auto &epoch = world_->calendar_epoch();
    save.calendar_year = epoch.year;
    save.month = epoch.month;
    save.day = epoch.day;
    save.hour = epoch.hour;
    save.minute = epoch.minute;
    save.second = epoch.second;
    save.tick_in_second = epoch.tick_in_second;
    const auto runtime_state = runtime_->snapshot_state();
    save.runtime = {runtime_state.pending_ticks, runtime_state.fractional_tick_numerator,
                    runtime_state.paused, runtime_state.faulted, runtime_state.fault_message};
    const auto scheduler_state = scheduler_.snapshot();
    if ((save.world_tick == 0 && scheduler_state.has_committed_tick) ||
        (save.world_tick != 0 && (!scheduler_state.has_committed_tick ||
                                  scheduler_state.last_committed_tick != save.world_tick)))
        throw std::logic_error("World and scheduler are not at the same committed tick boundary");
    for (const auto &e : scheduler_state.pending_events)
        if (!handlers_.supports_schema(e.event_type, e.payload.schema_version))
            throw std::logic_error("Cannot save a pending event without a compatible handler: " +
                                   e.event_type);
    save.scheduler_has_committed_tick = scheduler_state.has_committed_tick;
    save.scheduler_last_committed_tick = scheduler_state.last_committed_tick;
    save.scheduler_next_event_id = scheduler_state.next_event_id;
    save.scheduler_event_ids_exhausted = scheduler_state.event_ids_exhausted;
    save.scheduler_next_sequence = scheduler_state.next_sequence;
    save.scheduler_sequences_exhausted = scheduler_state.sequences_exhausted;
    for (const auto &e : scheduler_state.pending_events)
        save.pending_events.push_back(
            {e.id.value, e.order, e.event_type, e.payload.schema_version, e.payload.bytes});
    save.actions = ActionSystemPersistence::snapshot(pipeline_->actions());
    save.rng_streams = rng_streams_.snapshot();
    save.participants = participant_registry_.capture(participants_);
    save.participants.insert(save.participants.end(), opaque_optional_participants_.begin(),
                             opaque_optional_participants_.end());
    return save;
}
void WorldSessionSlot::save(const std::filesystem::path &path) const
{
    if (!active_)
        throw std::logic_error("No active WorldSession to save");
    write_atomic(path, active_->snapshot());
}
PersistenceStatus WorldSessionSlot::try_save(const std::filesystem::path &path) const noexcept
{
    try
    {
        save(path);
        return {};
    }
    catch (const std::system_error &e)
    {
        return {PersistenceErrorCode::io_failure, e.what()};
    }
    catch (const PersistenceException &e)
    {
        return {e.code(), e.what()};
    }
    catch (const std::invalid_argument &e)
    {
        return {PersistenceErrorCode::invalid_save, e.what()};
    }
    catch (const std::logic_error &e)
    {
        return {PersistenceErrorCode::unsafe_boundary, e.what()};
    }
    catch (const std::exception &e)
    {
        return {PersistenceErrorCode::restore_failure, e.what()};
    }
}
PersistenceStatus WorldSessionSlot::try_load(
    const std::filesystem::path &path, std::shared_ptr<const WorldDefinition> definition,
    EventHandlerRegistry handlers, ActionDefinitionRegistry action_definitions,
    core::time::MonotonicClock *monotonic_clock,
    SnapshotParticipantRegistry participant_registry) noexcept
{
    try
    {
        load(path, std::move(definition), std::move(handlers), std::move(action_definitions),
             monotonic_clock, std::move(participant_registry));
        return {};
    }
    catch (const std::system_error &e)
    {
        return {PersistenceErrorCode::io_failure, e.what()};
    }
    catch (const PersistenceException &e)
    {
        return {e.code(), e.what()};
    }
    catch (const std::invalid_argument &e)
    {
        return {PersistenceErrorCode::invalid_save, e.what()};
    }
    catch (const std::logic_error &e)
    {
        return {PersistenceErrorCode::unsafe_boundary, e.what()};
    }
    catch (const std::exception &e)
    {
        return {PersistenceErrorCode::restore_failure, e.what()};
    }
}
void WorldSessionSlot::load(const std::filesystem::path &path,
                            std::shared_ptr<const WorldDefinition> definition,
                            EventHandlerRegistry handlers,
                            ActionDefinitionRegistry action_definitions,
                            core::time::MonotonicClock *monotonic_clock,
                            SnapshotParticipantRegistry participant_registry)
{
    auto decoded = read_file(path);
    auto staging = WorldSession::restore(std::move(definition), decoded, std::move(handlers),
                                         std::move(action_definitions), monotonic_clock,
                                         std::move(participant_registry));
    active_.swap(staging);
}
} // namespace eldoria::simulation::persistence
