// Copyright (c) 2026 Ian Pike.
// SPDX-License-Identifier: LicenseRef-Azoth-Public-1.0 OR LicenseRef-Azoth-Commercial
//
// Licensed under the Azoth Public License, Version 1.0 (the "License"). You may
// not use this file except in compliance with the License. You may obtain a copy
// of the License in LICENSES/LicenseRef-Azoth-Public-1.0.txt or in a LICENSE
// file at the root of the repository or package that contains this file.
//
// Unless a Commercial License covers it, copying, modifying, distributing,
// deploying, installing, or running this file, or Training an AI System on it,
// with notice of the License accepts the License as its Section 8 provides. The
// License allows noncommercial use only, requires everything built from this
// file, including trained models and their weights, to be shared under the
// License with its source, and forbids Military Use and License Washing. Text
// and data mining of this file is reserved under Section 11.5 of the License.
//
// This file is provided "AS IS", WITHOUT WARRANTY OF ANY KIND. See the License
// for the terms governing it.
//
// Commercial licensing: ianpike98cs@gmail.com.

#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <random>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace azo::ranges
{
    namespace detail_generate_random
    {
        template <class G>
        concept random_engine =
            std::uniform_random_bit_generator<std::remove_reference_t<G>>;

        template <class R, class T>
        concept random_span_output =
            std::ranges::contiguous_range<R> &&
            std::ranges::sized_range<R> &&
            std::same_as<std::ranges::range_reference_t<R>, T &>;

        // Optional bulk hooks:
        //   void gen.generate_random_exact(std::span<result_type> output);
        //   void dist.generate_random_exact(std::span<result_type> output, G & gen);
        //
        // Hooks must match ordered scalar calls in both output values and final
        // engine/distribution stream state, for every length and batch partition.
        // They fill existing elements synchronously and do not retain the span.
        // The span promises no SIMD alignment beyond the element type's alignment.
        // Destination storage must not overlap engine/distribution state.
        struct generate_random_fn
        {
            template <class R, class G>
            requires random_engine<G> &&
                     std::ranges::output_range<R, std::invoke_result_t<G &>>
            constexpr std::ranges::borrowed_iterator_t<R>
            operator()(R && r, G && gen) const
            {
                using result_type = std::invoke_result_t<G &>;

                if constexpr (random_span_output<R, result_type> &&
                              requires(std::span<result_type> output)
                              {
                                  { gen.generate_random_exact(output) } -> std::same_as<void>;
                              })
                {
                    if !consteval
                    {
                        auto first = std::ranges::begin(r);
                        const auto count = static_cast<std::size_t>(std::ranges::size(r));

                        if (count != 0)
                        {
                            std::span<result_type> output{std::to_address(first), count};
                            gen.generate_random_exact(output);
                            first += static_cast<std::ranges::range_difference_t<R>>(count);
                        }

                        return first;
                    }
                }

                return std::ranges::generate(std::forward<R>(r), std::ref(gen));
            }

            template <class O, class S, class G>
            requires random_engine<G> &&
                     std::output_iterator<O, std::invoke_result_t<G &>> &&
                     std::sentinel_for<S, O>
            constexpr O operator()(O first, S last, G && gen) const
            {
                return (*this)(
                    std::ranges::subrange<O, S>{std::move(first), std::move(last)}, gen);
            }

            template <class R, class G, class D>
            requires random_engine<G> &&
                     std::invocable<D &, G &> &&
                     std::is_arithmetic_v<std::invoke_result_t<D &, G &>> &&
                     std::ranges::output_range<R, std::invoke_result_t<D &, G &>>
            constexpr std::ranges::borrowed_iterator_t<R>
            operator()(R && r, G && gen, D && dist) const
            {
                using result_type = std::invoke_result_t<D &, G &>;

                if constexpr (random_span_output<R, result_type> &&
                              requires(std::span<result_type> output)
                              {
                                  { dist.generate_random_exact(output, gen) } -> std::same_as<void>;
                              })
                {
                    if !consteval
                    {
                        auto first = std::ranges::begin(r);
                        const auto count = static_cast<std::size_t>(std::ranges::size(r));

                        if (count != 0)
                        {
                            std::span<result_type> output{std::to_address(first), count};
                            dist.generate_random_exact(output, gen);
                            first += static_cast<std::ranges::range_difference_t<R>>(count);
                        }

                        return first;
                    }
                }

                return std::ranges::generate(
                    std::forward<R>(r),
                    [&gen, &dist]
                    {
                        return std::invoke(dist, gen);
                    });
            }

            template <class O, class S, class G, class D>
            requires random_engine<G> &&
                     std::invocable<D &, G &> &&
                     std::is_arithmetic_v<std::invoke_result_t<D &, G &>> &&
                     std::output_iterator<O, std::invoke_result_t<D &, G &>> &&
                     std::sentinel_for<S, O>
            constexpr O operator()(O first, S last, G && gen, D && dist) const
            {
                return (*this)(
                    std::ranges::subrange<O, S>{std::move(first), std::move(last)}, gen, dist);
            }
        };
    } // namespace detail_generate_random

    inline constexpr detail_generate_random::generate_random_fn generate_random{};
} // namespace azo::ranges