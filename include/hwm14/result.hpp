/**
 * @file result.hpp
 * @brief Value-or-error return type retained for the compatibility API.
 * @author Watson
 */
#pragma once

#include <cassert>
#include <utility>
#include <variant>

namespace hwm14 {

/**
 * @brief Own either a successful result or a diagnostic.
 * @tparam T Type of the successful result.
 * @tparam E Type of the diagnostic, distinct from T.
 * @details Test has_value() or the boolean conversion before accessing
 *          the active alternative. New model calls use std::expected.
 */
template <typename T, typename E> class Result {
public:
  /**
   * @brief Construct a successful result.
   * @param[in] value Object to move into the result.
   * @return A result containing the supplied value.
   */
  static Result Ok(T value) {
    return Result(std::move(value));
  }

  /**
   * @brief Construct a failed result.
   * @param[in] error Diagnostic to move into the result.
   * @return A result containing the supplied error.
   */
  static Result Err(E error) {
    return Result(std::move(error));
  }

  /**
   * @brief Inspect which alternative is active.
   * @return True when value() may be accessed.
   */
  [[nodiscard]] bool has_value() const {
    return std::holds_alternative<T>(state_);
  }

  /**
   * @brief Test for success in a conditional expression.
   * @return The same value as has_value().
   */
  [[nodiscard]] explicit operator bool() const {
    return has_value();
  }

  /**
   * @brief Inspect the successful value.
   * @pre has_value() is true.
   * @return A const reference to the value owned by this result.
   */
  [[nodiscard]] const T& value() const {
    assert(has_value());
    return std::get<T>(state_);
  }

  /**
   * @brief Access the successful value for modification or transfer.
   * @pre has_value() is true.
   * @return A mutable reference to the value owned by this result.
   */
  [[nodiscard]] T& value() {
    assert(has_value());
    return std::get<T>(state_);
  }

  /**
   * @brief Inspect the diagnostic of a failed operation.
   * @pre has_value() is false.
   * @return A const reference to the diagnostic owned by this result.
   */
  [[nodiscard]] const E& error() const {
    assert(!has_value());
    return std::get<E>(state_);
  }

private:
  /**
   * @brief Initialize the value alternative for Ok().
   * @param[in] value Successful result to store.
   */
  explicit Result(T value) : state_(std::move(value)) {}

  /**
   * @brief Initialize the error alternative for Err().
   * @param[in] error Diagnostic to store.
   */
  explicit Result(E error) : state_(std::move(error)) {}

  std::variant<T, E> state_; ///< Owned value or diagnostic.
};

} // namespace hwm14
