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

#include "azoth/algorithms/fold.hpp"
#include "azoth/base/pp/noexcept.hpp"

#include <gtest/gtest.h>

#include <array>
#include <forward_list>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
	struct move_only_sum
	{
		std::unique_ptr<int> total;
	};

	struct counting_sentinel
	{
		friend constexpr bool operator==(const int * position, counting_sentinel) AZO_NOEXCEPT
		{
			return *position < 0;
		}
	};
} // namespace

TEST(Fold, EmptyRangeReturnsTheInitialValue)
{
	const std::vector<int> values;
	EXPECT_EQ(azo::ranges::fold_left(values, 7, std::plus<>{}), 7);
	EXPECT_EQ(azo::ranges::fold_left(values.begin(), values.end(), 7, std::plus<>{}), 7);
}

TEST(Fold, FoldsLeftToRight)
{
	const std::array<int, 3> values{ 1, 2, 3 };
	const auto text = azo::ranges::fold_left(values,
		std::string{ "0" },
		[](std::string acc, int value)
		{
			return acc + std::to_string(value);
		});
	EXPECT_EQ(text, "0123");
	EXPECT_EQ(azo::ranges::fold_left(values, 10, std::minus<>{}), 4);
}

TEST(Fold, AccumulatorTakesTheResultType)
{
	const std::array<int, 4> values{ 1, 2, 3, 4 };
	const auto mean = azo::ranges::fold_left(values,
		0,
		[](double acc, int value)
		{
			return acc + value * 0.5;
		});
	static_assert(std::is_same_v<decltype(mean), const double>);
	EXPECT_DOUBLE_EQ(mean, 5.0);
}

TEST(Fold, AcceptsSentinelsAndForwardRanges)
{
	const std::array<int, 4> values{ 2, 3, 4, -1 };
	EXPECT_EQ(azo::ranges::fold_left(values.data(), counting_sentinel{}, 1, std::multiplies<>{}), 24);

	const std::forward_list<int> list{ 5, 6, 7 };
	EXPECT_EQ(azo::ranges::fold_left(list, 0, std::plus<>{}), 18);
}

TEST(Fold, MovesTheAccumulator)
{
	const std::array<int, 3> values{ 1, 2, 3 };
	const auto folded = azo::ranges::fold_left(values,
		move_only_sum{ std::make_unique<int>(0) },
		[](move_only_sum acc, int value)
		{
			*acc.total += value;
			return acc;
		});
	EXPECT_EQ(*folded.total, 6);
}

TEST(Fold, IsConstexpr)
{
	static constexpr std::array<int, 4> values{ 1, 2, 3, 4 };
	static_assert(azo::ranges::fold_left(values, 0, std::plus<>{}) == 10);
	SUCCEED();
}
