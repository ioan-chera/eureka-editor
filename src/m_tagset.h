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
		Iterator(int &pointee, std::set<int> &rest) : item(&pointee), rest(rest)
		{
		}
		Iterator(const std::set<int>::iterator &pointee, std::set<int> &rest) : item(pointee), rest(rest)
		{
		}
		Iterator &operator++();
		bool operator !=(const Iterator &other) const
		{
			return item.index() != other.item.index() || (std::holds_alternative<std::set<int>::iterator>(item) && std::get<std::set<int>::iterator>(item) != std::get<std::set<int>::iterator>(other.item));
		}
		int operator*() const;
	private:
		std::variant<int *, std::set<int>::iterator> item;
		std::set<int> &rest;
	};
	class ConstIterator
	{
	public:
		ConstIterator(const int &pointee, const std::set<int> &rest) : item(&pointee), rest(rest)
		{
		}
		ConstIterator(const std::set<int>::const_iterator &pointee, const std::set<int> &rest) : item(pointee), rest(rest)
		{
		}
		ConstIterator &operator++();
		bool operator !=(const ConstIterator &other) const
		{
			return item.index() != other.item.index() || (std::holds_alternative<std::set<int>::const_iterator>(item) && std::get<std::set<int>::const_iterator>(item) != std::get<std::set<int>::const_iterator>(other.item));
		}
		int operator*() const;
	private:
		std::variant<const int *, std::set<int>::const_iterator> item;
		const std::set<int> &rest;
	};

	explicit TagSet(int value) : first(value), def(value)
	{
	}
	TagSet(const TagSet &other) = default;
	TagSet &operator=(const TagSet &other) = default;
	TagSet(TagSet &&other) = default;
	TagSet &operator=(TagSet &&other) = default;
	TagSet(const char *string, int defValue);

	Iterator begin()
	{
		return Iterator(first, more);
	}
	Iterator end()
	{
		return Iterator(more.end(), more);
	}
	ConstIterator begin() const
	{
		return ConstIterator(first, more);
	}
	ConstIterator end() const
	{
		return ConstIterator(more.cend(), more);
	}

	void add(int value);

	int main() const
	{
		return first;
	}

	TagSet operator+(const TagSet &other) const;
	bool operator==(const TagSet &other) const
	{
		return first == other.first && def == other.def && more == other.more;
	}

	bool contains(int tag) const
	{
		return first == tag || more.contains(tag);
	}

	bool hasNonDefault() const;

	void setOne(int value)
	{
		first = value;
		more.clear();
	}

	std::string toString() const;

private:
	int first;
	int def;
	std::set<int> more;
};

#endif
