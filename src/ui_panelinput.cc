//------------------------------------------------------------------------
//  Panel input fixing of problems
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2026      Ioan Chera
//  Copyright (C) 2001-2019 Andrew Apted
//  Copyright (C) 1997-2003 André Majorel et al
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
//
//  Based on Yadex which incorporated code from DEU 5.21 that was put
//  in the public domain in 1994 by Raphaël Quinet and Brendon Wyber.
//
//------------------------------------------------------------------------

#include "ui_panelinput.h"

#include "Instance.h"
#include "LineDef.h"
#include "m_game.h"
#include "Thing.h"
#include "ui_misc.h"
#include "ui_nombre.h"

#include "FL/Fl.H"
#include "FL/fl_draw.H"
#include "FL/Fl_Flex.H"

//
// Given a list of fields, assigns secondary callbacks
//
void PanelFieldFixUp::loadField(ICallback2 *field)
{
	if(field->getMainCallback())
		mOriginalCallbacks[field] = { field->getMainCallback(), field->getMainUserData() };
	field->setMainCallback(clearDirtyCallback, this);
	if(field->callback2())
		mOriginalCallbacks2[field] = { field->callback2(), field->user_data2() };
	field->callback2(setDirtyCallback, this);

	mAsCallback2[field->asWidget()] = field;
	mAsWidget[field] = field->asWidget();
}

void PanelFieldFixUp::loadFields(std::initializer_list<ICallback2 *> fields)
{
	for(ICallback2 *field : fields)
		loadField(field);
}

//
// Check all dirty flags and calls the callbacks. Meant to be called before
// any non-edit action!
//
void PanelFieldFixUp::checkDirtyFields()
{
	while(!mDirtyFields.empty())
	{
		ICallback2 *input = *mDirtyFields.begin();
		input->getMainCallback()(mAsWidget[input], this);
	}
}

//
// Convenience that also sets the dirty field. Only use it for targeted fields
//
void PanelFieldFixUp::setInputValue(ICallback2 *input, const char *value) noexcept
{
	input->setValue(value);
	mDirtyFields.erase(input);
}

//
// Set-callback for this
//
void PanelFieldFixUp::setDirtyCallback(Fl_Widget *widget, void *data)
{
	auto fixup = static_cast<PanelFieldFixUp *>(data);
	auto control = fixup->mAsCallback2[widget];
	fixup->mDirtyFields.insert(control);

	// Now also call its original one
	auto it = fixup->mOriginalCallbacks2.find(control);
	if(it != fixup->mOriginalCallbacks2.end())
		it->second.callback(widget, it->second.data);
}

MapItemBox::MapItemBox(Instance &inst, int X, int Y, int W, int H, const char *label) : Fl_Scroll(X, Y, W, H, label), inst(inst)
{
	new Fl_Box(X, 0, W, 6);	// use it to ensure padding

	scrollbar_size(3 * Fl::scrollbar_size() / 4);
	type(Fl_Scroll::VERTICAL);
}

//
// Clear-callback for this
//
void PanelFieldFixUp::clearDirtyCallback(Fl_Widget *widget, void *data)
{
	auto fixup = static_cast<PanelFieldFixUp *>(data);
	auto control = fixup->mAsCallback2[widget];
	fixup->mDirtyFields.erase(control);

	// Now also call its original one
	auto it = fixup->mOriginalCallbacks.find(control);
	if(it != fixup->mOriginalCallbacks.end())
		it->second.callback(widget, it->second.data);
}

void MapItemBox::SetObj(int _index, int _count)
{
	if (obj == _index && count == _count)
		return;

	obj   = _index;
	count = _count;

	which->SetIndex(obj);
	which->SetSelected(count);

	UpdateField();

	if (obj < 0)
		UnselectPics();

	redraw();
}

std::string tagsToString(const std::set<int> &tags)
{
	if(tags.empty())
		return "";
	std::string result;
	result.reserve(tags.size() * 5);
	for(int tag : tags)
	{
		if(!result.empty())
			result.push_back(',');
		result += std::to_string(tag);
	}
	return result;
}

std::set<int> parseMultiTag(const Instance &inst, const char *string, int baseval)
{
	// For Doom format, the tag field is visible, and is actually the action sector tag argument.
	// Preserve classic behavior where it's just atoi with zero default.
	// Under Hexen format, this tag field is unavailable, as we use the args instead, and lineid
	// isn't a separate property.
	if(inst.loaded.levelFormat == MapFormat::doom)
		return { atoi(string) };

	// UDMF here

	const char *pos = string;
	char *endptr;
	std::set<int> result;
	while(*pos)
	{
		long value = strtol(pos, &endptr, 10);
		if(endptr > pos)
		{
			result.insert((int)value);
			if(result.size() == 1 && !inst.conf.features.udmf_more_ids)
			{
				if(*result.begin() == baseval)
					return {};
				return result;
			}
			pos = endptr;
			continue;
		}
		++pos;
	}
	if(result.size() == 1 && result.contains(baseval))
		result.clear();
	return result;
}
