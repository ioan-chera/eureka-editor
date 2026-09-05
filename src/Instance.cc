//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2020-2026 Ioan Chera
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

#include "Instance.h"
#include <atomic>
#include <mutex>
#include <unordered_map>

Instance *gInstance;

static std::mutex sActiveInstancesMutex;
static std::unordered_map<int, Instance *> sActiveInstances;
static int sNextInstanceID;

Instance::Instance()
{
	std::lock_guard<std::mutex> lock(sActiveInstancesMutex);
	sActiveInstances[mID = sNextInstanceID++] = this;
}

Instance::~Instance()
{
	std::lock_guard<std::mutex> lock(sActiveInstancesMutex);
	sActiveInstances.erase(mID);
}

Instance *getInstanceByID(int instanceID)
{
	std::lock_guard<std::mutex> lock(sActiveInstancesMutex);
	auto it = sActiveInstances.find(instanceID);
	if(it == sActiveInstances.end())
		return nullptr;
	return it->second;
}
