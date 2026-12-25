/**
 * @file hwm14.hpp
 * @brief Single include for the C++23 wind model and the legacy YYDDD interface.
 * @author Watson
 */
#pragma once

#include "hwm14/model.hpp"

/**
 * @namespace hwm14
 * @brief Horizontal Wind Model 2014 wind queries, results and coefficient loading.
 *
 * Start with Model::load() and Model::evaluate(). Use Model::prepare_profile()
 * for many heights at the same time and ground position. All wind pairs use
 * north and east component order in the frame selected by the evaluation method.
 */

/**
 * @namespace hwm14::detail
 * @brief Internal readers, coefficient storage and numerical kernels for HWM14.123114.
 * @warning These implementation details can change independently of the installed API.
 */
