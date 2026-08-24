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

#include "m_tagset.h"
#include "lib_util.h"

TagSet::Iterator &TagSet::Iterator::operator++()
{
	std::visit(overloaded {
		[this](int *) {
			item = rest.begin();
		},
		[this](std::set<int>::iterator it) {
			item = ++it;
		}
	}, item);
	return *this;
}

int TagSet::Iterator::operator*() const
{
	return std::visit(overloaded {
		[](auto &&arg) {
			return *arg;
		}
	}, item);
}


TagSet::ConstIterator &TagSet::ConstIterator::operator++()
{
	std::visit(overloaded {
		[this](const int *) {
			item = rest.cbegin();
		},
		[this](std::set<int>::const_iterator it) {
			item = ++it;
		}
	}, item);
	return *this;
}

int TagSet::ConstIterator::operator*() const
{
	return std::visit(overloaded {
		[](auto &&arg) {
			return *arg;
		}
	}, item);
}

void TagSet::add(int value)
{
	if(value == first)
		return;
	if(value < first)
	{
		more.insert(first);
		first = value;
		return;
	}
	more.insert(value);
}
