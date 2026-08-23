//------------------------------------------------------------------------
//  TAG SET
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

#ifndef M_TAGSET_H_
#define M_TAGSET_H_

#include <set>
#include <variant>

class TagSet
{
public:
	class Iterator
	{
	public:
		explicit Iterator(int &pointee, std::set<int> &rest) : item(&pointee), rest(rest)
		{
		}
		explicit Iterator(const std::set<int>::iterator &pointee, std::set<int> &rest) : item(pointee), rest(rest)
		{
		}
		Iterator &operator++();
	private:
		std::variant<int *, std::set<int>::iterator> item;
		std::set<int> &rest;
	};

	explicit TagSet(int value) : first(value)
	{
	}

	Iterator begin()
	{
		return Iterator(first, more);
	}
	Iterator end()
	{
		return Iterator(more.end(), more);
	}
private:
	int first;
	std::set<int> more;
};

#endif
