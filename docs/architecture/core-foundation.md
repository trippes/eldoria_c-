# Core Foundation

## Purpose and dependency direction

Core contains platform-independent value types and contracts that do not depend on Simulation, App, rendering, persistence, or an operating-system API. Higher-level targets may depend on Core; Core must remain the lowest-level project target.

## Numeric contracts

- core::time::WorldTick remains the existing std::uint64_t alias. Its time-specific checked operations remain in core/time/world_tick.hpp.
- General integral checked addition, subtraction, multiplication, and conversion are provided by core/numeric/checked_arithmetic.hpp.
- Checked operations return false on range failure and leave the output argument unchanged.
- Signed overflow is never used as a detection mechanism.

## Identity

core::StrongId<Tag> provides distinct 64-bit identifier types. A zero value is invalid/unassigned; boolean conversion tests validity; comparison is value-based and only defined between the same tag type.

Simulation ActorId, ActionId, and EventId now use this shared type. Their existing .value, construction, ordering, and zero-invalid conventions remain available. Existing allocation/exhaustion rules remain owned by their respective systems.

## Mathematics

core::math::Vector2<T> provides two-dimensional floating-point vector arithmetic, dot product, Euclidean length, and distance. It deliberately does not define world coordinates, grid addressing, collision, physics, or region geometry. Integer coordinate arithmetic is excluded from this primitive to avoid silently introducing signed-overflow behavior.

## Deterministic random numbers

The versioned PCG-XSH-RR 64/32 implementation is owned by core::random::DeterministicRng. Algorithm identifier remains pcg32-xsh-rr-v1; seed, stream, continuation state, bounded rejection sampling, and existing output sequence are preserved. simulation::DeterministicRng and its state type remain compatibility aliases, so existing Simulation callers do not need to change.

## Errors and results

core::Error carries a stable ErrorCode plus a human-readable message. core::Diagnostic adds severity and context without owning a logging sink. core::Result<T> and core::Result<void> provide a value-based success/failure contract. Existing Simulation and persistence result types are intentionally not mass-migrated in this work; they remain valid local contracts.

## Time boundary

No new clock or time authority is introduced. WorldTick, MonotonicClock, WorldClock, and SimulationRuntime retain their established responsibilities. Only SimulationRuntime advances WorldClock; this document does not change the time-core invariants.

## Tests

eldoria_core_tests is an independent Catch2 target linked to eldoria::core, not to eldoria::simulation. It covers strong-ID type separation, checked numeric boundaries, vector operations, result contracts, and deterministic RNG continuation. The existing time/simulation test target remains unchanged and continues to provide regression coverage.
