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

#ifndef SECTOR_H_
#define SECTOR_H_

#include "m_strings.h"
#include <set>

struct ConfigData;

struct Sector
{
	int floorh = 0;
	int ceilh = 0;
	StringID floor_tex;
	StringID ceil_tex;
	int light = 160;
	int type = 0;
	std::set<int> tags;

	SString FloorTex() const noexcept;
	SString CeilTex() const noexcept;

	int HeadRoom() const
	{
		return ceilh - floorh;
	}

	void SetDefaults(const ConfigData &config);
};

#endif
