#pragma once
#include <string>
#include <stdexcept>
namespace eldoria::simulation::persistence {
enum class PersistenceErrorCode {
 none,
 io_failure,
 invalid_save,
 unsupported_version,
 incompatible_content,
 unsafe_boundary,
 restore_failure
};
class PersistenceException final : public std::invalid_argument {
public:
 PersistenceException(PersistenceErrorCode code,std::string message)
  :std::invalid_argument{message},code_{code}{}
 [[nodiscard]] PersistenceErrorCode code() const noexcept{return code_;}
private: PersistenceErrorCode code_;
};
struct PersistenceStatus final {
 PersistenceErrorCode code{PersistenceErrorCode::none};
 std::string message;
 [[nodiscard]] bool succeeded() const noexcept{return code==PersistenceErrorCode::none;}
 [[nodiscard]] explicit operator bool() const noexcept{return succeeded();}
};
} // namespace eldoria::simulation::persistence
