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

#include "m_tagset.h"
#include "gtest/gtest.h"

TEST(MTagSet, PopulateAndIterate)
{
	TagSet set(-1);

	set.add(7);
	set.add(2);
	set.add(-5);
	set.add(2);
	set.add(-1);
	set.add(7);

	std::vector<int> checklist;
	for(int n : set)
	{
		checklist.push_back(n);
	}

	ASSERT_EQ(checklist.size(), 4);
	ASSERT_EQ(checklist[0], -5);
	ASSERT_EQ(checklist[1], -1);
	ASSERT_EQ(checklist[2], 2);
	ASSERT_EQ(checklist[3], 7);
}
