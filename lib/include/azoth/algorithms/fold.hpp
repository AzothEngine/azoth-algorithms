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

#include <concepts>
#include <functional>
#include <iterator>
#include <ranges>
#include <type_traits>
#include <utility>

namespace azo::ranges
{
	namespace detail_fold
	{
		template <class F, class T, class I, class U>
		concept indirectly_binary_left_foldable_impl =
			std::movable<T> && std::movable<U> && std::convertible_to<T, U> && std::invocable<F &, U, std::iter_reference_t<I>> &&
			std::assignable_from<U &, std::invoke_result_t<F &, U, std::iter_reference_t<I>>>;

		template <class F, class T, class I>
		concept indirectly_binary_left_foldable =
			std::copy_constructible<F> && std::indirectly_readable<I> && std::invocable<F &, T, std::iter_reference_t<I>> &&
			std::convertible_to<std::invoke_result_t<F &, T, std::iter_reference_t<I>>, std::decay_t<std::invoke_result_t<F &, T, std::iter_reference_t<I>>>> &&
			indirectly_binary_left_foldable_impl<F, T, I, std::decay_t<std::invoke_result_t<F &, T, std::iter_reference_t<I>>>>;

		template <class InputIt, class Sentinel, class T, class F>
		[[nodiscard]] constexpr auto fold(InputIt first, Sentinel last, T init, F & operation)
		{
			using Accumulator = std::decay_t<std::invoke_result_t<F &, T, std::iter_reference_t<InputIt>>>;

			if (first == last)
			{
				return static_cast<Accumulator>(std::move(init));
			}

			Accumulator accumulator = std::invoke(operation, std::move(init), *first);
			for (++first; first != last; ++first)
			{
				accumulator = std::invoke(operation, std::move(accumulator), *first);
			}

			return accumulator;
		}

		struct fold_left
		{
			template <std::input_iterator InputIt, std::sentinel_for<InputIt> Sentinel, class T = std::iter_value_t<InputIt>,
				indirectly_binary_left_foldable<T, InputIt> F>
			[[nodiscard]] constexpr auto operator()(InputIt first, Sentinel last, T init, F operation) const
			{
				return detail_fold::fold(std::move(first), std::move(last), std::move(init), operation);
			}

			template <std::ranges::input_range Range, class T = std::ranges::range_value_t<Range>,
				indirectly_binary_left_foldable<T, std::ranges::iterator_t<Range>> F>
			// NOLINTNEXTLINE(*-missing-std-forward): Non-borrowed temporaries need lvalue access.
			[[nodiscard]] constexpr auto operator()(Range && range, T init, F operation) const
			{
				return detail_fold::fold(std::ranges::begin(range), std::ranges::end(range), std::move(init), operation);
			}
		};
	} // namespace detail_fold

	inline constexpr detail_fold::fold_left fold_left{};
} // namespace azo::ranges
