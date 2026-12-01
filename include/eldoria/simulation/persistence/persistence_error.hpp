#pragma once
#include <string>
namespace eldoria::simulation::persistence {
enum class PersistenceErrorCode {
 none,
 io_failure,
 invalid_save,
 unsafe_boundary,
 restore_failure
};
struct PersistenceStatus final {
 PersistenceErrorCode code{PersistenceErrorCode::none};
 std::string message;
 [[nodiscard]] bool succeeded() const noexcept{return code==PersistenceErrorCode::none;}
 [[nodiscard]] explicit operator bool() const noexcept{return succeeded();}
};
} // namespace eldoria::simulation::persistence
