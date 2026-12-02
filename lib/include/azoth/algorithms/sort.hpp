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

#include "azoth/base/attr/no_unique_address.hpp"
#include "azoth/base/pp/forward.hpp"
#include "azoth/base/pp/noexcept.hpp"
#include "azoth/core/debug/assert.hpp"
#include "azoth/core/stl/allocator.hpp"
#include "azoth/core/stl/array.hpp"
#include "azoth/core/stl/scope_exit.hpp"
#include "azoth/core/stl/unchecked_access.hpp"

#include <algorithm>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace azo::ranges
{
	enum class radix_order : int
	{
		eAscending,
		eDescending
	};

	template <class T, class Allocator = azo::std_allocator<T>>
	requires std::same_as<typename std::allocator_traits<Allocator>::value_type, T> && std::same_as<typename std::allocator_traits<Allocator>::pointer, T *>
	class radix_sort_workspace
	{
		using traits = std::allocator_traits<Allocator>;

	public:
		explicit radix_sort_workspace(Allocator allocator = {}) AZO_NOEXCEPT_COND(std::is_nothrow_move_constructible_v<Allocator>)
			: m_allocator(std::move(allocator))
		{
		}

		radix_sort_workspace(const radix_sort_workspace &)			   = delete;
		radix_sort_workspace & operator=(const radix_sort_workspace &) = delete;

		radix_sort_workspace(radix_sort_workspace && other) AZO_NOEXCEPT_COND(std::is_nothrow_move_constructible_v<Allocator>)
			: m_allocator(std::move(other.m_allocator)),
			  m_data(std::exchange(other.m_data, nullptr)),
			  m_capacity(std::exchange(other.m_capacity, 0))
		{
		}

		radix_sort_workspace & operator=(radix_sort_workspace &&) = delete;

		~radix_sort_workspace()
		{
			if (m_data != nullptr)
			{
				traits::deallocate(m_allocator, m_data, m_capacity);
			}
		}

		void reserve(std::size_t capacity)
		{
			if (capacity <= m_capacity)
			{
				return;
			}

			T * const data = traits::allocate(m_allocator, capacity);
			if (m_data != nullptr)
			{
				traits::deallocate(m_allocator, m_data, m_capacity);
			}

			m_data	   = data;
			m_capacity = capacity;
		}

		[[nodiscard]] std::size_t capacity() const AZO_NOEXCEPT
		{
			return m_capacity;
		}

		[[nodiscard]] T * data() AZO_NOEXCEPT
		{
			return m_data;
		}

	private:
		AZO_ATTR_NO_UNIQUE_ADDRESS Allocator m_allocator;
		T * m_data			   = nullptr;
		std::size_t m_capacity = 0;
	};

	namespace detail_radix_sort
	{
		template <class K>
		concept radix_key = std::integral<std::remove_cvref_t<K>> || std::is_enum_v<std::remove_cvref_t<K>> ||
							(std::floating_point<std::remove_cvref_t<K>> && std::numeric_limits<std::remove_cvref_t<K>>::is_iec559 &&
								((sizeof(std::remove_cvref_t<K>) == sizeof(std::uint32_t) && std::numeric_limits<std::remove_cvref_t<K>>::digits == 24) ||
									(sizeof(std::remove_cvref_t<K>) == sizeof(std::uint64_t) && std::numeric_limits<std::remove_cvref_t<K>>::digits == 53)));

		template <class R>
		concept mutable_contiguous_range =
			std::ranges::contiguous_range<R> && std::ranges::sized_range<R> &&
			std::same_as<std::ranges::range_reference_t<R>, std::ranges::range_value_t<R> &> && std::is_move_constructible_v<std::ranges::range_value_t<R>> &&
			std::is_move_assignable_v<std::ranges::range_value_t<R>> && std::destructible<std::ranges::range_value_t<R>>;

		template <class P, class T>
		concept radix_projection = std::regular_invocable<P &, const T &> && radix_key<std::invoke_result_t<P &, const T &>>;

		template <radix_key K>
		[[nodiscard]] constexpr auto normalize_key(K key) AZO_NOEXCEPT
		{
			if constexpr (std::is_enum_v<K>)
			{
				return normalize_key(std::to_underlying(key));
			}
			else if constexpr (std::same_as<K, bool>)
			{
				return static_cast<std::uint8_t>(key);
			}
			else if constexpr (std::integral<K>)
			{
				using U				= std::make_unsigned_t<K>;
				constexpr auto sign = static_cast<U>(U{ 1 } << (std::numeric_limits<U>::digits - 1));
				const auto bits		= static_cast<U>(key);
				if constexpr (std::is_signed_v<K>)
				{
					return static_cast<U>(bits ^ sign);
				}
				else
				{
					return bits;
				}
			}
			else
			{
				// IEEE-754 binary32/binary64, ordered by encoded bit pattern.
				using U			 = std::conditional_t<sizeof(K) == sizeof(std::uint32_t), std::uint32_t, std::uint64_t>;
				constexpr U sign = U{ 1 } << (std::numeric_limits<U>::digits - 1);
				const U bits	 = std::bit_cast<U>(key);
				return (bits & sign) != 0 ? static_cast<U>(~bits) : static_cast<U>(bits ^ sign);
			}
		}

		template <radix_order Order, radix_key K>
		[[nodiscard]] constexpr auto encode_key(K key) AZO_NOEXCEPT
		{
			const auto bits = normalize_key(key);
			using U			= std::remove_cv_t<decltype(bits)>;
			if constexpr (Order == radix_order::eDescending)
			{
				return static_cast<U>(~bits);
			}
			else
			{
				return bits;
			}
		}

		template <std::size_t Bits, std::size_t Pass, class U>
		[[nodiscard]] constexpr std::size_t digit(U key) AZO_NOEXCEPT
		{
			constexpr auto mask = (std::size_t{ 1 } << Bits) - 1;

			return static_cast<std::size_t>(key >> (Bits * Pass)) & mask;
		}

		// Insertion sort is stable and avoids histogram setup on small ranges.
		template <class T, class KeyOf>
		void insertion_sort(T * data, std::size_t size, KeyOf & key_of)
		{
			for (std::size_t i = 1; i < size; ++i)
			{
				const auto key = key_of(azo::unchecked_access(data, i));
				if (!(key < key_of(azo::unchecked_access(data, i - 1))))
				{
					continue;
				}

				T value(std::move(azo::unchecked_access(data, i)));
				auto j = i;
				do
				{
					azo::unchecked_access(data, j) = std::move(azo::unchecked_access(data, j - 1));
					--j;
				} while (j != 0 && key < key_of(azo::unchecked_access(data, j - 1)));

				azo::unchecked_access(data, j) = std::move(value);
			}
		}

		template <std::size_t Bits, bool RawScratch, class Count, class T, class KeyOf, class GetScratch>
		void radix_passes(T * data, std::size_t size, KeyOf & key_of, GetScratch & get_scratch)
		{
			using U						  = std::invoke_result_t<KeyOf &, const T &>;
			constexpr std::size_t buckets = std::size_t{ 1 } << Bits;
			constexpr std::size_t passes  = (std::numeric_limits<U>::digits + Bits - 1) / Bits;
			using pass_sequence			  = std::make_index_sequence<passes>;

			azo::array<azo::array<Count, buckets>, passes> histograms{};
			const auto first_key = key_of(*data);
			const auto count_key = [&]<std::size_t... I>(U key, std::index_sequence<I...>)
			{
				(++azo::get<I>(histograms)[digit<Bits, I>(key)], ...);
			};

			count_key(first_key, pass_sequence{});
			for (std::size_t i = 1; i < size; ++i)
			{
				count_key(key_of(azo::unchecked_access(data, i)), pass_sequence{});
			}

			T * const scratch = get_scratch(size);
			T * src			  = data;
			T * dst			  = scratch;

			std::size_t constructed = 0;
			const azo::scope_exit destroyScratch([&]() AZO_NOEXCEPT
			{
				if constexpr (RawScratch)
				{
					std::destroy_n(scratch, constructed);
				}
			});

			const auto scatter = [&]<std::size_t Pass>()
			{
				auto & cursors = azo::get<Pass>(histograms);

				if (cursors[digit<Bits, Pass>(first_key)] == static_cast<Count>(size))
				{
					return;
				}

				Count offset = 0;
				for (auto & cursor : cursors)
				{
					const Count count = cursor;
					cursor			  = offset;
					offset += count;
				}

				if constexpr (RawScratch)
				{
					if (constructed == 0)
					{
						const auto starts = cursors;
						azo::scope_exit destroyPartial([&]() AZO_NOEXCEPT
						{
							for (std::size_t b = 0; b < buckets; ++b)
							{
								std::destroy_n(dst + starts[b], cursors[b] - starts[b]);
							}
						});

						for (std::size_t i = 0; i < size; ++i)
						{
							const auto b = digit<Bits, Pass>(key_of(azo::unchecked_access(src, i)));
							std::construct_at(dst + cursors[b], std::move(azo::unchecked_access(src, i)));
							++cursors[b];
						}

						destroyPartial.release();
						constructed = size;
						std::swap(src, dst);

						return;
					}
				}

				// Forward scatter preserves the order of equal digits.
				for (std::size_t i = 0; i < size; ++i)
				{
					const auto b	  = digit<Bits, Pass>(key_of(azo::unchecked_access(src, i)));
					azo::unchecked_access(dst, cursors[b]++) = std::move(azo::unchecked_access(src, i));
				}

				std::swap(src, dst);
			};

			[&]<std::size_t... I>(std::index_sequence<I...>)
			{
				(scatter.template operator()<I>(), ...);
			}(pass_sequence{});

			// An odd number of executed passes leaves the result in scratch.
			if (src != data)
			{
				std::move(src, src + size, data);
			}
		}

		template <std::size_t Bits, radix_order Order, std::size_t SmallThreshold, bool RawScratch, class T, class Proj, class GetScratch>
		void sort(T * data, std::size_t size, Proj & projection, GetScratch get_scratch)
		{
			static_assert(Bits >= 1 && Bits <= 11, "Radix width must be in [1, 11]");
			static_assert(Order == radix_order::eAscending || Order == radix_order::eDescending);

			if (size < 2)
			{
				return;
			}

			const auto key_of = [&projection](const T & value)
			{
				return encode_key<Order>(std::invoke(projection, value));
			};

			if (size <= SmallThreshold)
			{
				insertion_sort(data, size, key_of);
				return;
			}

			auto previous = key_of(*data);
			std::size_t i = 1;
			for (; i < size; ++i)
			{
				const auto key = key_of(azo::unchecked_access(data, i));
				if (key < previous)
				{
					break;
				}

				previous = key;
			}

			if (i == size)
			{
				return;
			}

			// 32-bit offsets reduce histogram footprint on 64-bit platforms.
			if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t))
			{
				if (size > std::numeric_limits<std::uint32_t>::max())
				{
					radix_passes<Bits, RawScratch, std::size_t>(data, size, key_of, get_scratch);
					return;
				}
			}

			radix_passes<Bits, RawScratch, std::uint32_t>(data, size, key_of, get_scratch);
		}
	} // namespace detail_radix_sort

	template <std::size_t Bits = 8, radix_order Order = radix_order::eAscending, std::size_t SmallThreshold = 32, detail_radix_sort::mutable_contiguous_range R,
		class Allocator, class Proj = std::identity>
	requires detail_radix_sort::radix_projection<Proj, std::ranges::range_value_t<R>>
	void radix_sort(R && range, radix_sort_workspace<std::ranges::range_value_t<R>, Allocator> & workspace, Proj projection = {})
	{
		detail_radix_sort::sort<Bits, Order, SmallThreshold, true>(std::ranges::data(range),
			static_cast<std::size_t>(std::ranges::size(range)),
			projection,
			[&workspace](std::size_t size)
			{
				workspace.reserve(size);
				return workspace.data();
			});
	}

	template <std::size_t Bits = 8, radix_order Order = radix_order::eAscending, std::size_t SmallThreshold = 32, detail_radix_sort::mutable_contiguous_range R,
		class Proj = std::identity>
	requires detail_radix_sort::radix_projection<Proj, std::ranges::range_value_t<R>>
	void radix_sort(R && range, std::span<std::ranges::range_value_t<R>> scratch, Proj projection = {})
	{
		auto * const data = std::ranges::data(range);
		const auto size	  = static_cast<std::size_t>(std::ranges::size(range));
		AZO_ASSERT(scratch.size() >= size, "radix sort scratch is too small", scratch.size(), size);
		AZO_ASSERT((size == 0 || !std::less{}(scratch.data(), data + size) || !std::less{}(data, scratch.data() + size)), "radix sort scratch overlaps input");

		detail_radix_sort::sort<Bits, Order, SmallThreshold, false>(data,
			size,
			projection,
			[scratch](std::size_t)
			{
				return scratch.data();
			});
	}

	template <std::size_t Bits = 8, radix_order Order = radix_order::eAscending, std::size_t SmallThreshold = 32, detail_radix_sort::mutable_contiguous_range R,
		class Proj = std::identity>
	requires detail_radix_sort::radix_projection<Proj, std::ranges::range_value_t<R>>
	void radix_sort(R && range, Proj projection = {})
	{
		radix_sort_workspace<std::ranges::range_value_t<R>> workspace;
		radix_sort<Bits, Order, SmallThreshold>(AZO_FWD(range), workspace, std::move(projection));
	}
} // namespace azo::ranges
