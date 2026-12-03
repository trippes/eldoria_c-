#pragma once

#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace eldoria::core
{

enum class ErrorCode
{
    none, invalid_argument, out_of_range, overflow, invalid_state,
    not_found, unsupported, io_error, internal_error
};

struct Error final
{
    ErrorCode code{ErrorCode::none};
    std::string message;
    [[nodiscard]] friend bool operator==(const Error&, const Error&) = default;
};

enum class DiagnosticSeverity
{
    trace,
    info,
    warning,
    error
};

/// Structured diagnostic data; presentation and logging sinks belong to adapters.
struct Diagnostic final
{
    DiagnosticSeverity severity{DiagnosticSeverity::info};
    ErrorCode code{ErrorCode::none};
    std::string message;
    std::string context;
    [[nodiscard]] friend bool operator==(const Diagnostic&, const Diagnostic&) = default;
};

template <typename T>
class Result final
{
public:
    [[nodiscard]] static Result success(T value) { return Result{std::move(value)}; }
    [[nodiscard]] static Result failure(Error error) { return Result{std::move(error)}; }
    [[nodiscard]] bool has_value() const noexcept { return std::holds_alternative<T>(storage_); }
    [[nodiscard]] explicit operator bool() const noexcept { return has_value(); }
    [[nodiscard]] const T& value() const& { return std::get<T>(storage_); }
    [[nodiscard]] T& value() & { return std::get<T>(storage_); }
    [[nodiscard]] T&& value() && { return std::get<T>(std::move(storage_)); }
    [[nodiscard]] const Error& error() const& { return std::get<Error>(storage_); }
private:
    explicit Result(T value) : storage_{std::move(value)} {}
    explicit Result(Error error) : storage_{std::move(error)} {}
    std::variant<T, Error> storage_;
};

template <>
class Result<void> final
{
public:
    [[nodiscard]] static Result success() { return Result{}; }
    [[nodiscard]] static Result failure(Error error) { return Result{std::move(error)}; }
    [[nodiscard]] bool has_value() const noexcept { return !error_.has_value(); }
    [[nodiscard]] explicit operator bool() const noexcept { return has_value(); }
    [[nodiscard]] const Error& error() const& { return error_.value(); }
private:
    Result() = default;
    explicit Result(Error error) : error_{std::move(error)} {}
    std::optional<Error> error_{};
};

} // namespace eldoria::core
