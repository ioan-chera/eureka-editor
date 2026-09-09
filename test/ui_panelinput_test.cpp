//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2026 Ioan Chera
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 2
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//------------------------------------------------------------------------

#include "ui_panelinput.h"
#include "Instance.h"
#include "gtest/gtest.h"

TEST(UIPanelInput, TagsToString)
{
	ASSERT_EQ(tagsToString({}), "");
	ASSERT_EQ(tagsToString({4}), "4");
	ASSERT_EQ(tagsToString({4, 7, 9}), "4,7,9");
}

TEST(UIPanelInput, ParseDoomTag)
{
	Instance inst;
	inst.loaded.levelFormat = MapFormat::doom;

	ASSERT_EQ(parseMultiTag(inst, "", 0), std::set<int>{0});
	ASSERT_EQ(parseMultiTag(inst, "fake", 0), std::set<int>{0});
	ASSERT_EQ(parseMultiTag(inst, "4", 0), std::set<int>{4});
	ASSERT_EQ(parseMultiTag(inst, "3,4,5", 0), std::set<int>{3});
	ASSERT_EQ(parseMultiTag(inst, "3 4 5", 0), std::set<int>{3});
}

TEST(UIPanelInput, ParseUDMFSingleTags)
{
	Instance inst;
	inst.loaded.levelFormat = MapFormat::udmf;
	inst.conf.features.udmf_more_ids = false;

	ASSERT_EQ(parseMultiTag(inst, "", 0), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "", -1), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "fake", 0), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "4", 0), std::set<int>{4});
	ASSERT_EQ(parseMultiTag(inst, "3 4 5", 0), (std::set<int>{3}));
	ASSERT_EQ(parseMultiTag(inst, "3, 4 and 5", 0), (std::set<int>{3}));
	ASSERT_EQ(parseMultiTag(inst, "0, 1, 2", 0), (std::set<int>{}));
	ASSERT_EQ(parseMultiTag(inst, "0", -1), (std::set<int>{0}));
	ASSERT_EQ(parseMultiTag(inst, "0", 0), (std::set<int>{}));
	ASSERT_EQ(parseMultiTag(inst, "-1", -1), (std::set<int>{}));
}

TEST(UIPanelInput, ParseUDMFMultiTags)
{
	Instance inst;
	inst.loaded.levelFormat = MapFormat::udmf;
	inst.conf.features.udmf_more_ids = true;

	ASSERT_EQ(parseMultiTag(inst, "", 0), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "", -1), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "fake", 0), std::set<int>{});
	ASSERT_EQ(parseMultiTag(inst, "4", 0), std::set<int>{4});
	ASSERT_EQ(parseMultiTag(inst, "3 4 5", 0), (std::set<int>{3, 4, 5}));
	ASSERT_EQ(parseMultiTag(inst, "3, 4 and 5", 0), (std::set<int>{3, 4, 5}));
	ASSERT_EQ(parseMultiTag(inst, "0, 1, 2", 0), (std::set<int>{0, 1, 2}));
	ASSERT_EQ(parseMultiTag(inst, "0", -1), (std::set<int>{0}));
	ASSERT_EQ(parseMultiTag(inst, "0", 0), (std::set<int>{}));
	ASSERT_EQ(parseMultiTag(inst, "-1", -1), (std::set<int>{}));
}
