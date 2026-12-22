
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2022 Ioan Chera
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

#ifndef LINEDEF_H_
#define LINEDEF_H_

#include "Side.h"
#include <set>

class LineDef
{
public:
	// https://github.com/UZDoom/UZDoom/blob/b5cce32ecb5414ce55f53cb9cdaabf508190549c/specs/udmf_zdoom.txt#L131-L145
	enum class AutoMapStyle : int
	{
		normal = 0,
		oneSided = 1,
		twoSided = 2,
		differentFloor = 3,
		differentCeiling = 4,
		floor3DBorder = 5,
		specialNonDoor = 6,
		secret = 7,
		unexplored = 8,
		locked = 9,
		teleporter = 10,
		exit = 11,
		unexploredSecret = 12,
		portal = 13,
	};

	int start = 0;
	int end = 0;
	int right = -1;
	int left = -1;

	int flags = 0;
	unsigned udmfFlags = 0;
	int type = 0;
	int arg1 = 0;

	// Hexen stuff  [NOTE: tag is 'arg1']
	int arg2 = 0;
	int arg3 = 0;
	int arg4 = 0;
	int arg5 = 0;

	std::set<int> lineids;
	int locknumber;
	AutoMapStyle automapstyle;

public:
	bool TouchesVertex(int v_num) const
	{
		return (start == v_num) || (end == v_num);
	}

	//
	// Assuming TouchesVertex(v_num), return the other one. Undefined otherwise.
	//
	int OtherVertex(int v_num) const
	{
		return start == v_num ? end : start;
	}

	bool NoSided() const
	{
		return (right < 0) && (left < 0);
	}

	bool OneSided() const
	{
		return (right >= 0) && (left < 0);
	}

	bool TwoSided() const
	{
		return (right >= 0) && (left >= 0);
	}

	// side is either SIDE_LEFT or SIDE_RIGHT
	int WhatSideDef(Side side) const;

	int Arg(int which /* 1..5 */) const
	{
		if (which == 1) return arg1;
		if (which == 2) return arg2;
		if (which == 3) return arg3;
		if (which == 4) return arg4;
		if (which == 5) return arg5;

		return 0;
	}
};

#endif
