//------------------------------------------------------------------------
//  LINEDEF PANEL
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2026      Ioan Chera
//  Copyright (C) 2007-2018 Andrew Apted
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

#include "Errors.h"
#include "Instance.h"

#include "main.h"
#include "ui_args.h"
#include "ui_misc.h"
#include "ui_window.h"

#include "e_checks.h"
#include "e_cutpaste.h"
#include "e_linedef.h"
#include "e_main.h"
#include "e_things.h"
#include "LineDef.h"
#include "m_game.h"
#include "Sector.h"
#include "SideDef.h"
#include "w_rawdef.h"

#include "FL/Fl_Flex.H"

#include <algorithm>


#define MLF_ALL_AUTOMAP  \
	MLF_Secret | MLF_Mapped | MLF_DontDraw | MLF_XDoom_Translucent

#define DESC_LABEL "Desc: "
#define TAG_LABEL "Tag: "

enum
{
	INSET_TOP = 6,
	INSET_BOTTOM = 5,

	SPACING_BELOW_NOMBRE = 4,

	TYPE_INPUT_X = 58,
	TYPE_INPUT_WIDTH = 75,

	BUTTON_SPACING = 10,
	CHOOSE_BUTTON_WIDTH = 80,

	GEN_BUTTON_WIDTH = 55,
	GEN_BUTTON_RIGHT_PADDING = 10,

	DESC_INSET = 10,
	DESC_WIDTH = 48,

	SPAC_WIDTH = 57,

	TAG_WIDTH = 64,
	ARG_WIDTH = 42,

	SPACING_BEFORE_FLAGS = 15,
	FLAGS_SECTION_HEADER_HEIGHT = 23,
};


class line_flag_CB_data_c
{
public:
	UI_LineBox *parent;
	bool isUDMF;
	int mask;

	line_flag_CB_data_c(UI_LineBox *_parent, bool _isUDMF, int _mask) :
		parent(_parent), isUDMF(_isUDMF), mask(_mask)
	{ }
};

//
// UI_LineBox Constructor
//
UI_LineBox::UI_LineBox(Instance &inst, int X, int Y, int W, int H, const char *label) :
    MapItemBox(inst, X, Y, W, H, label)
{
	box(FL_FLAT_BOX); // (FL_THIN_UP_BOX);

	X += PANEL_INSET;
	Y += INSET_TOP;

	W -= 2 * PANEL_INSET;
	H -= INSET_TOP + INSET_BOTTOM;


	which = new UI_Nombre(X + NOMBRE_INSET, Y, W - 2 * NOMBRE_INSET, NOMBRE_HEIGHT, "Linedef");

	Y += which->h() + SPACING_BELOW_NOMBRE;


	type = new UI_DynInput(X + TYPE_INPUT_X, Y, TYPE_INPUT_WIDTH, TYPE_INPUT_HEIGHT, "Type: ");
	type->align(FL_ALIGN_LEFT);
	type->callback(type_callback, this);
	type->callback2(dyntype_callback, this);
	type->when(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY);
	type->type(FL_INT_INPUT);

	choose = new Fl_Button(type->x() + type->w() + BUTTON_SPACING, Y, CHOOSE_BUTTON_WIDTH, TYPE_INPUT_HEIGHT, "Choose");
	choose->callback(button_callback, this);

	gen = new Fl_Button(choose->x() + choose->w() + BUTTON_SPACING, Y, GEN_BUTTON_WIDTH, TYPE_INPUT_HEIGHT, "Gen");
	gen->callback(button_callback, this);

	Y += type->h() + INPUT_SPACING;

	desc = new Fl_Output(type->x(), Y, W - type->x(), TYPE_INPUT_HEIGHT);
	desc->align(FL_ALIGN_LEFT);

	actkind = new Fl_Choice(type->x(), Y, SPAC_WIDTH, TYPE_INPUT_HEIGHT);
	// this order must match the SPAC_XXX constants
	actkind->add(getActivationMenuString());
	actkind->value(getActivationCount());
	actkind->callback(flags_callback, new line_flag_CB_data_c(this, false,
															  MLF_Activation | MLF_Repeatable));
	actkind->textsize(12);
	actkind->deactivate();
	actkind->label(DESC_LABEL);
	actkind->align(FL_ALIGN_LEFT);
	actkind->hide();

	udmfActivationLabel = new Fl_Box(X, Y, W, TYPE_INPUT_HEIGHT, DESC_LABEL);
	udmfActivationLabel->align(FL_ALIGN_INSIDE | FL_ALIGN_RIGHT);
	udmfActivation = new Fl_Menu_Button(type->x(), Y, SPAC_WIDTH, TYPE_INPUT_HEIGHT);
	udmfActivation->callback(udmfActivation_callback, this);
	udmfActivation->deactivate();
	udmfActivation->labelsize(10);
	udmfActivation->hide();

	Y += desc->h() + INPUT_SPACING;

	tagLengthRow = new Fl_Group(X, Y, W, TYPE_INPUT_HEIGHT);

	tag = new UI_DynIntInput(type->x(), Y, TAG_WIDTH, TYPE_INPUT_HEIGHT, TAG_LABEL);
	tag->align(FL_ALIGN_LEFT);
	tag->callback(tag_callback, this);
	tag->when(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY);

	length = new UI_DynIntInput(type->x() + W/2, Y, TAG_WIDTH, TYPE_INPUT_HEIGHT, "Length: ");
	length->align(FL_ALIGN_LEFT);
	length->callback(length_callback, this);
	length->when(FL_WHEN_RELEASE | FL_WHEN_ENTER_KEY);

	tagLengthRow->end();

	argsBox = new UI_ArgsBox(which->x(), Y, mFixUp, inst.level);
	argsBox->setCallbackFunction(std::bind_front(&UI_LineBox::argsCallback, this));
	argsBox->hide();

	UISpan span = UI_GetFlexSpan(*argsBox, 1, 1);
	actkind->resize(span.start, actkind->y(), span.width, actkind->h());
	udmfActivation->resize(span.start, udmfActivation->y(), span.width, udmfActivation->h());
	span = UI_GetFlexSpan(*argsBox, 0, 1);
	udmfActivationLabel->resize(span.start, udmfActivationLabel->y(),
								span.width, udmfActivationLabel->h());

	Y += tag->h() + SPACING_BEFORE_FLAGS;

	span = UI_GetFlexSpan(*argsBox, 1, 4);
	locks = new UI_ArgField(span.start, Y, span.width, tag->h(), mFixUp);
	locks->align(FL_ALIGN_LEFT);
	locks->label("Lock: ");
	locks->callback(lock_callback, this);
	locks->hide();

	Y += tag->h() + SPACING_BEFORE_FLAGS;

	// Height will be adjusted
	flagsSection = new Fl_Group(X, Y, W, 100);

	Fl_Box *flags = new Fl_Box(FL_FLAT_BOX, X+10, Y, 64, FLAGS_SECTION_HEADER_HEIGHT + 1, "Flags: ");
	flags->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);

	f_automap = new Fl_Choice(X+W-118, Y, 104, 22, "Map: ");
	f_automap->add("Normal|Invisible|Mapped|Secret|MapSecret");
	f_automap->value(0);
	f_automap->callback(flags_callback, new line_flag_CB_data_c(this, false, MLF_ALL_AUTOMAP));

	f_automap_udmf = new Fl_Menu_Button(f_automap->x(), f_automap->y(), f_automap->w(),
										f_automap->h());
	f_automap_udmf->callback(udmfAutomap_callback, this);
	f_automap_udmf->hide();
	f_automap_udmf_label = new Fl_Box(f_automap->x() - TYPE_INPUT_WIDTH, f_automap->y(),
									  TYPE_INPUT_WIDTH, f_automap->h(), "Map: ");
	f_automap_udmf_label->align(FL_ALIGN_RIGHT | FL_ALIGN_INSIDE);
	f_automap_udmf_label->hide();

	flagsSection->end();
	flagsSection->resizable(nullptr);

	// Placement is placeholder here
	// If present this will never be in the group
	f_automap_style = new Fl_Choice(f_automap->x(), f_automap->y(), f_automap->w(), f_automap->h());
	f_automap_style->add("No override|One-sided|Two-sided|Other floor|Other ceiling|"
						 "3D floor|Special|Secret|Unexplored|Locked|Teleporter|Exit|"
						 "Unseen secr.|Portal");
	f_automap_style->value(0);
	f_automap_style->callback(udmfAutomapStyle_callback, this);
	f_automap_style->hide();

	Y += FLAGS_SECTION_HEADER_HEIGHT;

	// Leave space; dynamic flags will be created in UpdateGameInfo and side boxes moved accordingly
	Y += 29;


	front = new UI_SideBox(inst, x(), Y, w(), 140, 0);

	Y += front->h() + 14;


	back = new UI_SideBox(inst, x(), Y, w(), 140, 1);

	Y += back->h();

	mFixUp.loadFields({type, length, tag});
	argsBox->loadToFixUp();
	locks->loadToFixUp();

	end();

	resizable(nullptr);
}


void UI_LineBox::type_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	// support hexadecimal
	int new_type = (int)strtol(box->type->value(), NULL, 0);

	if (! box->inst.edit.Selected->empty())
	{
		EditOperation op(box->inst.level.basis);
		op.setMessageForSelection("edited type of", *box->inst.edit.Selected);

		for (sel_iter_c it(*box->inst.edit.Selected) ; !it.done() ; it.next())
		{
			op.changeLinedef(*it, &LineDef::type, new_type);
		}
	}
}


void UI_LineBox::lock_callback(Fl_Widget *w, void *data)
{
	auto box = static_cast<UI_LineBox *>(data);
	if(box->inst.edit.Selected->empty())
		return;
	int new_lock = box->locks->value();
	EditOperation op(box->inst.level.basis);
	op.setMessageForSelection("edited lock of", *box->inst.edit.Selected);
	for(sel_iter_c it(*box->inst.edit.Selected); !it.done(); it.next())
		op.changeLinedef(*it, &LineDef::locknumber, new_lock);
}


void UI_LineBox::dyntype_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	if (box->obj < 0)
		return;

	// support hexadecimal
	int new_type = (int)strtol(box->type->value(), NULL, 0);

	SString gen_desc = M_GeneralizedLineDescription(box->inst.conf, new_type);

	if (!gen_desc.empty())
	{
		box->desc->value(gen_desc.c_str());
	}
	else
	{
		const linetype_t &info = box->inst.conf.getLineType(new_type);
		box->desc->value(info.desc.c_str());
	}

	box->inst.main_win->browser->UpdateGenType(new_type);
}


void UI_LineBox::SetTexOnLine(EditOperation &op, int ld, StringID new_tex, int e_state, int parts)
{
	bool opposite = (e_state & FL_SHIFT);

	const auto L = inst.level.linedefs[ld];

	// handle the selected texture boxes
	if (parts != 0)
	{
		if (L->OneSided())
		{
			if (parts & PART_RT_LOWER)
				op.changeSidedef(L->right, SideDef::F_MID_TEX,   new_tex);
			if (parts & PART_RT_UPPER)
				op.changeSidedef(L->right, SideDef::F_UPPER_TEX, new_tex);
            if (parts & PART_RT_RAIL)
                op.changeSidedef(L->right, SideDef::F_LOWER_TEX, new_tex);

			return;
		}

		if (inst.level.getRight(*L))
		{
			if (parts & PART_RT_LOWER)
				op.changeSidedef(L->right, SideDef::F_LOWER_TEX, new_tex);
			if (parts & PART_RT_UPPER)
				op.changeSidedef(L->right, SideDef::F_UPPER_TEX, new_tex);
			if (parts & PART_RT_RAIL)
				op.changeSidedef(L->right, SideDef::F_MID_TEX,   new_tex);
		}

		if (inst.level.getLeft(*L))
		{
			if (parts & PART_LF_LOWER)
				op.changeSidedef(L->left, SideDef::F_LOWER_TEX, new_tex);
			if (parts & PART_LF_UPPER)
				op.changeSidedef(L->left, SideDef::F_UPPER_TEX, new_tex);
			if (parts & PART_LF_RAIL)
				op.changeSidedef(L->left, SideDef::F_MID_TEX,   new_tex);
		}
		return;
	}

	// middle click : set mid-masked texture on both sides
	if (e_state & FL_BUTTON2)
	{
		if (! L->TwoSided())
			return;

		// convenience: set lower unpeg on first change
		if (! (L->flags & MLF_LowerUnpegged)  &&
		    is_null_tex(inst.level.getRight(*L)->MidTex()) &&
		    is_null_tex(inst.level.getLeft(*L)->MidTex()) )
		{
			op.changeLinedef(ld, &LineDef::flags, L->flags | MLF_LowerUnpegged);
		}

		op.changeSidedef(L->left,  SideDef::F_MID_TEX, new_tex);
		op.changeSidedef(L->right, SideDef::F_MID_TEX, new_tex);
		return;
	}

	// one-sided case: set the middle texture only
	if (! L->TwoSided())
	{
		int sd = (L->right >= 0) ? L->right : L->left;

		if (sd < 0)
			return;

		op.changeSidedef(sd, SideDef::F_MID_TEX, new_tex);
		return;
	}

	// modify an upper texture
	int sd1 = L->right;
	int sd2 = L->left;

	if (e_state & FL_BUTTON3)
	{
		// back ceiling is higher?
		if (inst.level.getSector(*inst.level.getLeft(*L)).ceilh > inst.level.getSector(*inst.level.getRight(*L)).ceilh)
			std::swap(sd1, sd2);

		if (opposite)
			std::swap(sd1, sd2);

		op.changeSidedef(sd1, SideDef::F_UPPER_TEX, new_tex);
	}
	// modify a lower texture
	else
	{
		// back floor is lower?
		if (inst.level.getSector(*inst.level.getLeft(*L)).floorh < inst.level.getSector(*inst.level.getRight(*L)).floorh)
			std::swap(sd1, sd2);

		if (opposite)
			std::swap(sd1, sd2);

		const auto S = inst.level.sidedefs[sd1];

		// change BOTH upper and lower when they are the same
		// (which is great for windows).
		//
		// Note: we only do this for LOWERS (otherwise it'd be
		// impossible to set them to different textures).

		if (S->lower_tex == S->upper_tex)
			op.changeSidedef(sd1, SideDef::F_UPPER_TEX, new_tex);

		op.changeSidedef(sd1, SideDef::F_LOWER_TEX, new_tex);
	}
}

//
// Check sidedefs dirty fields
//
void UI_LineBox::checkSidesDirtyFields()
{
	front->checkDirtyFields();
	back->checkDirtyFields();
}

int UI_LineBox::getActivationCount() const
{
	return inst.conf.features.player_use_passthru_activation ? 14 : 12;
}
const char *UI_LineBox::getActivationMenuString() const
{
	return inst.conf.features.player_use_passthru_activation ?
		"W1|WR|S1|SR|M1|MR|G1|GR|P1|PR|X1|XR|S1+|SR+|??" :
		"W1|WR|S1|SR|M1|MR|G1|GR|P1|PR|X1|XR|??";
}

void UI_LineBox::SetTexture(const char *tex_name, int e_state, int uiparts)
{
	StringID new_tex = BA_InternaliseString(tex_name);

	// this works a bit differently than other ways, we don't modify a
	// widget and let it update the map, instead we update the map and
	// let the widget(s) get updated.  That's because we do different
	// things depending on whether the line is one-sided or two-sided.

	if (! inst.edit.Selected->empty())
	{
        // WARNING: translate uiparts to be valid for a one-sided line
        if(inst.level.isLinedef(obj) && inst.level.linedefs[obj]->OneSided())
        {
            uiparts = (uiparts & PART_RT_UPPER) |
                      (uiparts & PART_RT_LOWER ? PART_RT_RAIL : 0) |
                      (uiparts & PART_RT_RAIL ? PART_RT_LOWER : 0);
        }

        mFixUp.checkDirtyFields();
		checkSidesDirtyFields();

		EditOperation op(inst.level.basis);
		op.setMessageForSelection("edited texture on", *inst.edit.Selected);

		for (sel_iter_c it(*inst.edit.Selected) ; !it.done() ; it.next())
		{
			int p2 = inst.edit.Selected->get_ext(*it);

			// only use parts explicitly selected in 3D view when no
			// parts in the linedef panel are selected.
			if (! (uiparts == 0 && p2 > 1))
				p2 = uiparts;

			SetTexOnLine(op, *it, new_tex, e_state, p2);
		}
	}

	UpdateField();
	UpdateSides();

	redraw();
}


void UI_LineBox::SetLineType(int new_type)
{
	if (obj < 0)
	{
///		Beep("No lines selected");
		return;
	}

	auto buffer = SString(new_type);

	mFixUp.checkDirtyFields();
	checkSidesDirtyFields();

	mFixUp.setInputValue(type, buffer.c_str());
	type->do_callback();
}


void UI_LineBox::CB_Copy(int uiparts)
{
	// determine which sidedef texture to grab from
	const char *name = NULL;

	mFixUp.checkDirtyFields();
	checkSidesDirtyFields();

	for (int pass = 0 ; pass < 2 ; pass++)
	{
		UI_SideBox *SD = (pass == 0) ? front : back;

		for (int b = 0 ; b < 3 ; b++)
		{
			int try_part = PART_RT_LOWER << (b + pass * 4);

			if ((uiparts & try_part) == 0)
				continue;

			const char *b_name = (b == 0) ? SD->l_tex->value() :
								 (b == 1) ? SD->u_tex->value() :
											SD->r_tex->value();
			SYS_ASSERT(b_name);

			if (name && y_stricmp(name, b_name) != 0)
			{
				inst.Beep("multiple textures");
				return;
			}

			name = b_name;
		}
	}

	Texboard_SetTex(name, inst.conf);

	inst.Status_Set("copied %s", name);
}


void UI_LineBox::CB_Paste(int uiparts, StringID new_tex)
{
	// iterate over selected linedefs
	if (inst.edit.Selected->empty())
		return;

	mFixUp.checkDirtyFields();
	checkSidesDirtyFields();

	{
		EditOperation op(inst.level.basis);
		op.setMessage("pasted %s", BA_GetString(new_tex).c_str());

		for (sel_iter_c it(*inst.edit.Selected) ; !it.done() ; it.next())
		{
			const auto L = inst.level.linedefs[*it];

			for (int pass = 0 ; pass < 2 ; pass++)
			{
				int sd = (pass == 0) ? L->right : L->left;
				if (sd < 0)
					continue;

				int uiparts2 = pass ? (uiparts >> 4) : uiparts;

                // WARNING: different meaning of lower/railing between
                // UI panel and elsewhere. Here we know it's UI
                if (uiparts2 & PART_RT_LOWER)
                    op.changeSidedef(sd, SideDef::F_LOWER_TEX, new_tex);

                if (uiparts2 & PART_RT_UPPER)
                    op.changeSidedef(sd, SideDef::F_UPPER_TEX, new_tex);

                if (uiparts2 & PART_RT_RAIL)
                    op.changeSidedef(sd, SideDef::F_MID_TEX, new_tex);
			}
		}
	}

	UpdateField();
	UpdateSides();

	redraw();
}


bool UI_LineBox::ClipboardOp(EditCommand op)
{
	if (obj < 0)
		return false;

	int uiparts = front->GetSelectedPics() | (back->GetSelectedPics() << 4);

	if (uiparts == 0)
		uiparts = front->GetHighlightedPics() | (back->GetHighlightedPics() << 4);

	if (uiparts == 0)
		return false;

	switch (op)
	{
		case EditCommand::copy:
			CB_Copy(uiparts);
			break;

		case EditCommand::paste:
			CB_Paste(uiparts, Texboard_GetTexNum(inst.conf));
			break;

		case EditCommand::cut:	// Cut
			CB_Paste(uiparts, BA_InternaliseString(inst.conf.default_wall_tex));
			break;

		case EditCommand::del: // Delete
			CB_Paste(uiparts, BA_InternaliseString("-"));
			break;
	}

	return true;
}


void UI_LineBox::BrowsedItem(BrowserMode kind, int number, const char *name, int e_state)
{
	if (kind == BrowserMode::textures || kind == BrowserMode::flats)
	{
		int front_pics = front->GetSelectedPics();
		int  back_pics =  back->GetSelectedPics();

		// this can be zero, invoking special behavior (based on mouse button)
		int uiparts = front_pics | (back_pics << 4);

		SetTexture(name, e_state, uiparts);
	}
	else if (kind == BrowserMode::lineTypes)
	{
		SetLineType(number);
	}
}

void UI_LineBox::tag_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	if (! box->inst.edit.Selected->empty())
	{
		box->inst.level.checks.tagsApplyNewValue(parseMultiTag(box->inst, box->tag->value(), -1),
												 false);
	}
}


void UI_LineBox::flags_callback(Fl_Widget *w, void *data)
{
	line_flag_CB_data_c *l_f_c = (line_flag_CB_data_c *)data;

	UI_LineBox *box = l_f_c->parent;

	bool isUDMF = l_f_c->isUDMF;
	int mask = l_f_c->mask;
	CompoundFlags new_flags = box->CalcFlags();

	if (! box->inst.edit.Selected->empty())
	{
		box->mFixUp.checkDirtyFields();
		box->checkSidesDirtyFields();

		EditOperation op(box->inst.level.basis);
		op.setMessageForSelection("edited flags of", *box->inst.edit.Selected);

		for (sel_iter_c it(*box->inst.edit.Selected); !it.done(); it.next())
		{
			const auto L = box->inst.level.linedefs[*it];

			// only change the bits specified in 'mask'.
			// this is important when multiple linedefs are selected.
			if(isUDMF)
			{
				op.changeLinedef(*it, &LineDef::udmfFlags, (L->udmfFlags & ~mask) |
								 (new_flags.udmf & mask));
			}
			else
			{
				op.changeLinedef(*it, &LineDef::flags, (L->flags & ~mask) |
								 (new_flags.classic & mask));
			}
		}
	}
}


void UI_LineBox::argsCallback(int index, int value)
{
	static int LineDef::*const fields[] = {
		&LineDef::arg1,
		&LineDef::arg2,
		&LineDef::arg3,
		&LineDef::arg4,
		&LineDef::arg5
	};

	if(inst.loaded.levelFormat != MapFormat::udmf)
		value = clamp(0, value, 255);

	if (! inst.edit.Selected->empty())
	{
		EditOperation op(inst.level.basis);
		op.setMessageForSelection("edited args of", *inst.edit.Selected);

		for (sel_iter_c it(*inst.edit.Selected); !it.done(); it.next())
		{
			op.changeLinedef(*it, fields[index], value);
		}
	}
}


void UI_LineBox::length_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	int new_len = atoi(box->length->value());

	// negative values are allowed, it moves the start vertex
	new_len = clamp(-32768, new_len, 32768);

	box->inst.level.linemod.setLinedefsLength(new_len);
}


void UI_LineBox::button_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	if (w == box->choose)
	{
		box->inst.main_win->BrowserMode(BrowserMode::lineTypes);
		return;
	}

	if (w == box->gen)
	{
		box->inst.main_win->BrowserMode(BrowserMode::generalized);
		return;
	}
}


void UI_LineBox::udmfActivation_callback(Fl_Widget *w, void *data)
{
	UI_LineBox *box = (UI_LineBox *)data;

	if (box->inst.edit.Selected->empty())
		return;

	auto button = static_cast<Fl_Menu_Button *>(w);
	int index = button->value();
	bool selected = !!(box->udmfActivationItems[index].flags & FL_MENU_VALUE);

	box->mFixUp.checkDirtyFields();

	{
		EditOperation op(box->inst.level.basis);
		op.setMessageForSelection("edited activation of", *box->inst.edit.Selected);
		for (sel_iter_c it(*box->inst.edit.Selected); !it.done(); it.next())
		{
			unsigned udmfFlags = box->inst.level.linedefs[*it]->udmfFlags;
			if(selected)
				op.changeLinedef(*it, &LineDef::udmfFlags, udmfFlags | box->udmfActivations[index].flag);
			else
				op.changeLinedef(*it, &LineDef::udmfFlags, udmfFlags & ~box->udmfActivations[index].flag);
		}
	}

	button->popup();
}


void UI_LineBox::udmfAutomap_callback(Fl_Widget *w, void *data)
{
	auto box = static_cast<UI_LineBox *>(data);
	if(box->inst.edit.Selected->empty())
		return;

	auto button = static_cast<Fl_Menu_Button *>(w);
	int index = button->value();
	bool selected = !!(box->f_automap_udmf_menu_items[index].flags & FL_MENU_VALUE);
	box->mFixUp.checkDirtyFields();

	{
		EditOperation op(box->inst.level.basis);
		op.setMessageForSelection("edited automap settings of", *box->inst.edit.Selected);
		for (sel_iter_c it(*box->inst.edit.Selected); !it.done(); it.next())
		{
			const UDMFAutomapFlag &flag = box->f_automap_udmf_flags[index];
			if(flag.isUDMF)
			{
				const unsigned flags = box->inst.level.linedefs[*it]->udmfFlags;
				if(selected)
					op.changeLinedef(*it, &LineDef::udmfFlags, flags | flag.flag);
				else
					op.changeLinedef(*it, &LineDef::udmfFlags, flags & ~flag.flag);
			}
			else
			{
				const int flags = box->inst.level.linedefs[*it]->flags;
				if(selected)
					op.changeLinedef(*it, &LineDef::flags, flags | (int)flag.flag);
				else
					op.changeLinedef(*it, &LineDef::flags, flags & (int)~flag.flag);
			}
		}
	}

	button->popup();
}


void UI_LineBox::udmfAutomapStyle_callback(Fl_Widget *w, void *data)
{
	auto box = static_cast<UI_LineBox *>(data);
	if(box->inst.edit.Selected->empty())
		return;
	auto choice = static_cast<const Fl_Choice *>(w);
	EditOperation op(box->inst.level.basis);
	op.setMessageForSelection("edited automap override of", *box->inst.edit.Selected);
	for (sel_iter_c it(*box->inst.edit.Selected); !it.done(); it.next())
	{
		op.changeLinedef(*it, &LineDef::automapstyle, static_cast<LineDef::AutoMapStyle>(choice->value()));
	}
}


//------------------------------------------------------------------------

void UI_LineBox::UpdateField()
{
	if(inst.level.isLinedef(obj))
		CalcLength();
	else
		mFixUp.setInputValue(length, "");

	argsBox->trackLabels();
	argsBox->clear(mFixUp);

	if (inst.level.isLinedef(obj))
	{
		const auto L = inst.level.linedefs[obj];

		if(inst.loaded.levelFormat == MapFormat::udmf)
			mFixUp.setInputValue(tag, tagsToString(inst.level.linedefs[obj]->lineids).c_str());
		else
			mFixUp.setInputValue(tag, SString(inst.level.linedefs[obj]->arg1).c_str());

		if (inst.loaded.levelFormat != MapFormat::doom)
			argsBox->populate(mFixUp, inst.conf, *L);
	}
	else
	{
		mFixUp.setInputValue(length, "");
		mFixUp.setInputValue(tag, "");
	}

	if(argsBox->visible() && argsBox->labelsChanged())
		redraw();

	if (inst.level.isLinedef(obj))
	{
		const auto L = inst.level.linedefs[obj];

		int right_mask = SolidMask(L.get(), Side::right);
		int  left_mask = SolidMask(L.get(), Side::left);

		front->SetObj(L->right, right_mask, L->TwoSided());
		 back->SetObj(L->left,   left_mask, L->TwoSided());
	}
	else
	{
		front->SetObj(SETOBJ_NO_LINE, 0, false);
		 back->SetObj(SETOBJ_NO_LINE, 0, false);
	}

	if (inst.level.isLinedef(obj))
	{
		int type_num = inst.level.linedefs[obj]->type;

		mFixUp.setInputValue(type, SString(type_num).c_str());

		SString gen_desc = M_GeneralizedLineDescription(inst.conf, type_num);

		if (!gen_desc.empty())
		{
			desc->value(gen_desc.c_str());
		}
		else
		{
			const linetype_t &info = inst.conf.getLineType(type_num);
			desc->value(info.desc.c_str());
		}

		inst.main_win->browser->UpdateLineTypeHighlight(type_num);
		inst.main_win->browser->UpdateGenType(type_num);
	}
	else
	{
		mFixUp.setInputValue(type, "");
		desc->value("");
		choose->label("Choose");

		inst.main_win->browser->UpdateGenType(0);
	}

	if (inst.level.isLinedef(obj))
	{
		actkind->activate();
		udmfActivation->activate();

		const auto &L = inst.level.linedefs[obj];

		FlagsFromInt(L->flags, L->udmfFlags);

		SString acronym;
		for(size_t i = 0; i < udmfActivations.size(); ++i)
		{
			const UDMFActivation &activation = udmfActivations[i];
			if(L->udmfFlags & activation.flag)
			{
				udmfActivationItems[i].flags |= FL_MENU_VALUE;
				acronym.push_back(activation.letter);
			}
			else
				udmfActivationItems[i].flags &= ~FL_MENU_VALUE;
		}
		udmfActivation->copy_label(acronym.c_str());

		std::vector<size_t> selected;
		for(size_t i = 0; i < f_automap_udmf_flags.size(); ++i)
		{
			const UDMFAutomapFlag &flag = f_automap_udmf_flags[i];
			if(flag.isUDMF)
			{
				if(L->udmfFlags & flag.flag)
				{
					f_automap_udmf_menu_items[i].flags |= FL_MENU_VALUE;
					selected.push_back(i);
				}
				else
					f_automap_udmf_menu_items[i].flags &= ~FL_MENU_VALUE;
			}
			else
			{
				if(L->flags & (int)flag.flag)
				{
					f_automap_udmf_menu_items[i].flags |= FL_MENU_VALUE;
					selected.push_back(i);
				}
				else
					f_automap_udmf_menu_items[i].flags &= ~FL_MENU_VALUE;
			}
		}
		if(selected.empty())
			acronym = "Normal";
		else if(selected.size() == 1)
			acronym = f_automap_udmf_flags[selected[0]].label;
		else
		{
			acronym.clear();
			for(size_t i : selected)
				acronym += f_automap_udmf_flags[i].shortLabel;
		}
		f_automap_udmf->activate();
		f_automap_udmf->copy_label(acronym.c_str());

		if(inst.loaded.levelFormat == MapFormat::udmf &&
		   inst.conf.udmf_line_fields & udmf_line_locknumber && locks->visible())
		{
			if(L->locknumber)
			{
				bool found = false;
				for(const KeyType &type : inst.conf.key_types)
					if(type.id == L->locknumber)
					{
						locks->setInputValue(SString::printf("%d: %s", L->locknumber,
															 type.label.c_str()).c_str());
						found = true;
						break;
					}
				if(!found)
					locks->setInputValue(std::to_string(L->locknumber).c_str());
			}
			else
				locks->setInputValue("0: default");
			locks->updateFlags();
		}
		f_automap_style->activate();
		f_automap_style->value(static_cast<int>(L->automapstyle));
	}
	else
	{
		FlagsFromInt(0, 0);
		for(Fl_Menu_Item &item : udmfActivationItems)
			item.flags &= ~FL_MENU_VALUE;

		actkind->value(getActivationCount());  // show as "??"
		actkind->deactivate();
		udmfActivation->deactivate();
		udmfActivation->label("");
		f_automap_udmf->deactivate();
		f_automap_udmf->label("");
		locks->setInputValue("");
		f_automap_style->deactivate();
		f_automap_style->value(0);
	}
}


void UI_LineBox::UpdateSides()
{
	front->UpdateField();
	 back->UpdateField();
}


void UI_LineBox::UnselectPics()
{
	front->UnselectPics();
	 back->UnselectPics();
}


void UI_LineBox::CalcLength()
{
	// ASSERT(obj >= 0);

	int n = obj;

	float len_f = static_cast<float>(inst.level.calcLength(*inst.level.linedefs[n]));

	char buffer[128];
	snprintf(buffer, sizeof(buffer), "%1.0f", len_f);

	mFixUp.setInputValue(length, buffer);
}


void UI_LineBox::FlagsFromInt(int lineflags, unsigned udmfflags)
{
	// compute activation
	if (inst.loaded.levelFormat != MapFormat::doom)
	{
		int new_act = (lineflags & MLF_Activation) >> 9;

		new_act |= (lineflags & MLF_Repeatable) ? 1 : 0;

		// show "??" for unknown values
		int count = getActivationCount();
		if (new_act > count) new_act = count;

		actkind->value(new_act);
	}

	if (lineflags & MLF_DontDraw)
		f_automap->value(1);
	else if(lineflags & MLF_Mapped && lineflags & MLF_Secret)
		f_automap->value(4);
	else if (lineflags & MLF_Secret)
		f_automap->value(3);
	else if (lineflags & MLF_Mapped)
		f_automap->value(2);
	else
		f_automap->value(0);

	// Set dynamic line flag buttons
	for(const auto &btn : flagButtons)
		if(btn.button)
		{
			if(btn.info->isUDMF)
				btn.button->value((udmfflags & btn.info->value) ? 1 : 0);
			else
				btn.button->value((lineflags & btn.info->value) ? 1 : 0);
		}
}


UI_LineBox::CompoundFlags UI_LineBox::CalcFlags() const
{
	int lineflags = 0;
	unsigned udmfflags = 0;

	switch (f_automap->value())
	{
		case 0: /* Normal    */; break;
		case 1: /* Invisible */ lineflags |= MLF_DontDraw; break;
		case 2: /* Mapped    */ lineflags |= MLF_Mapped; break;
		case 3: /* Secret    */ lineflags |= MLF_Secret; break;
		case 4: /* MapSecret */ lineflags |= MLF_Mapped | MLF_Secret; break;
	}

	// Activation for non-DOOM formats
	if (inst.loaded.levelFormat != MapFormat::doom)
	{
		int actval = actkind->value();
		if (actval >= getActivationCount())
			actval = 0;
		lineflags |= (actval << 9);
	}

	// Apply dynamic flags
	for(const auto &btn : flagButtons)
	{
		if(btn.button && btn.button->value())
		{
			if(btn.info->isUDMF)
				udmfflags |= btn.info->value;
			else
				lineflags |= btn.info->value;
		}
	}

	return { .classic = lineflags, .udmf = udmfflags };
}


void UI_LineBox::UpdateTotal(const Document &doc) noexcept
{
	which->SetTotal(doc.numLinedefs());
}


int UI_LineBox::SolidMask(const LineDef *L, Side side) const
{
	SYS_ASSERT(L);

	if (L->left < 0 && L->right < 0)
		return 0;

	if (L->left < 0 || L->right < 0)
		return SOLID_MID;

	const Sector *right = &inst.level.getSector(*inst.level.getRight(*L));
	const Sector * left = &inst.level.getSector(*inst.level.getLeft(*L));

	if (side == Side::left)
		std::swap(left, right);

	int mask = 0;

	if (right->floorh < left->floorh)
		mask |= SOLID_LOWER;

	// upper texture of "-" is OK between two skies
	bool two_skies = inst.is_sky(right->CeilTex()) && inst.is_sky(left->CeilTex());

	if (right-> ceilh > left-> ceilh && !two_skies)
		mask |= SOLID_UPPER;

	return mask;
}


void UI_LineBox::UpdateGameInfo(const LoadingData &loaded, const ConfigData &config)
{
	static const UDMFActivation kBaseUDMFActivations[] =
	{
		{ MLF_UDMF_playercross,   "Player crosses",  'W' },
		{ MLF_UDMF_playeruse,     "Player uses",     'S' },
		{ MLF_UDMF_monstercross,  "Monster crosses", 'M' },
		{ MLF_UDMF_monsteruse,    "Monster uses",    'N' },
		{ MLF_UDMF_impact,        "Impact",          'G' },
		{ MLF_UDMF_playerpush,    "Player pushes",   'P' },
		{ MLF_UDMF_monsterpush,   "Monster pushes",  'Q' },
		{ MLF_UDMF_missilecross,  "Missile crosses", 'X' },
		{ MLF_UDMF_repeatspecial, "Repeatable",      'R' },
	};

	choose->label("Choose");

	if (loaded.levelFormat != MapFormat::doom)
	{
		UISpan span = UI_GetFlexSpan(*argsBox, 1, 1);
		type->resize(span.start, type->y(), span.width, type->h());
		span = UI_GetFlexSpan(*argsBox, 2, 2);
		choose->resize(span.start, choose->y(), span.width, choose->h());
		if(loaded.levelFormat == MapFormat::hexen)
		{
			tagLengthRow->hide();
			udmfActivationLabel->hide();
			udmfActivation->hide();
			actkind->clear();
			actkind->add(getActivationMenuString());
			actkind->show();

			locks->hide();

			// Do not use argsBox height as it also includes the text space
			flagsSection->position(flagsSection->x(), argsBox->y() + TYPE_INPUT_HEIGHT +
								   SPACING_BEFORE_FLAGS);

			f_automap->show();
			f_automap_udmf->hide();
			f_automap_udmf_label->hide();
			f_automap_style->hide();
		}
		else	// UDMF
		{
			actkind->hide();
			udmfActivation->clear();
			udmfActivations.assign(kBaseUDMFActivations, kBaseUDMFActivations + lengthof(kBaseUDMFActivations));
#define CHECK(a, text, c) if(config.udmf_line_fields & udmf_line_ ## a) \
udmfActivations.push_back({MLF_UDMF_ ## a, (text), (c)})
			CHECK(checkswitchrange, "Finite switch range", 'r');
			CHECK(firstsideonly, "Front side only", 'f');
			CHECK(playeruseback, "Usable from back", 'b');
			CHECK(walking, "Only from ground", 'w');
			CHECK(anycross, "Anything crosses", 'A');
			CHECK(monsteractivate, "Monsters can activate", 'm');
#undef CHECK
			udmfActivationItems.reserve(lengthof(kBaseUDMFActivations));
			for(const UDMFActivation &activation : udmfActivations)
			{
				udmfActivationItems.push_back({.text = activation.label, .flags = FL_MENU_TOGGLE});
				if(activation.flag == MLF_UDMF_repeatspecial &&
				   udmfActivations.size() > lengthof(kBaseUDMFActivations))
				{
					udmfActivationItems.back().flags |= FL_MENU_DIVIDER;
				}
			}
			udmfActivationItems.push_back({ 0 });
			udmfActivationLabel->show();
			udmfActivation->menu(udmfActivationItems.data());
			udmfActivation->show();

			// Tag and length return in UDMF, tag being line-ID now
			tagLengthRow->show();

			if(config.features.udmf_more_ids)
			{
				span = UI_GetFlexSpan(*argsBox, 1, 2);
				tag->type(FL_NORMAL_INPUT);
				tag->label("IDs: ");
				length->label("Length:");	// no more room for space!
			}
			else
			{
				span = UI_GetFlexSpan(*argsBox, 1, 1);
				tag->type(FL_INT_INPUT);
				tag->label("ID: ");
				length->label("Length: ");	// leave room for space
			}
			tag->resize(span.start, tag->y(), span.width, tag->h());

			span = UI_GetFlexSpan(*argsBox, 4, 1);
			length->resize(span.start, length->y(), span.width, length->h());

			tagLengthRow->position(tagLengthRow->x(), argsBox->y() + argsBox->h());

			if(config.udmf_line_fields & udmf_line_locknumber && !config.key_types.empty())
			{
				std::vector<KeyType> key_types = config.key_types;
				for(KeyType &type : key_types)
					if(!type.id)
					{
						type.label = "default";
						break;
					}
				locks->setAsLock(key_types);
				locks->position(locks->x(), tagLengthRow->y() + tagLengthRow->h() + INPUT_SPACING);
				locks->show();
				flagsSection->position(flagsSection->x(), locks->y() + locks->h() +
									   SPACING_BEFORE_FLAGS);
			}
			else
			{
				locks->hide();
				flagsSection->position(flagsSection->x(), tagLengthRow->y() + tagLengthRow->h() +
									   SPACING_BEFORE_FLAGS);
			}
			f_automap->hide();

			f_automap_udmf_flags = std::vector<UDMFAutomapFlag>{
				{ MLF_DontDraw, false, "Invisible", "Inv" },
				{ MLF_Mapped, false, "Mapped", "Map" },
				{ MLF_Secret, false, "Secret", "Sec" },
			};
			if(config.udmf_line_fields & udmf_line_revealed)
				f_automap_udmf_flags.push_back({
					MLF_UDMF_revealed, true, "Revealed", "Rev"
				});
			f_automap_udmf_menu_items.clear();
			f_automap_udmf_menu_items.reserve(f_automap_udmf_flags.size() + 1);
			for(const UDMFAutomapFlag &flag : f_automap_udmf_flags)
			{
				f_automap_udmf_menu_items.push_back({
					.text = flag.label,
					.flags = FL_MENU_TOGGLE
				});
			}
			f_automap_udmf_menu_items.push_back({});
			f_automap_udmf->menu(f_automap_udmf_menu_items.data());
			f_automap_udmf->show();
			f_automap_udmf_label->show();

			if(config.udmf_line_fields & udmf_line_automapstyle)
			{
				flagsSection->remove(f_automap_udmf_label);
				flagsSection->remove(f_automap_udmf);
				add(f_automap_udmf_label);
				add(f_automap_udmf);

				const int rowY = flagsSection->y() - SPACING_BEFORE_FLAGS + INPUT_SPACING;

				span = UI_GetFlexSpan(*argsBox, 0, 1);
				f_automap_udmf_label->resize(span.start, rowY, span.width,
											 f_automap->h());
				span = UI_GetFlexSpan(*argsBox, 1, 2);
				f_automap_udmf->resize(span.start, rowY, span.width, f_automap->h());
				span = UI_GetFlexSpan(*argsBox, 3, 2);
				f_automap_style->resize(span.start, rowY, span.width, f_automap->h());
				f_automap_style->show();

				flagsSection->position(flagsSection->x(),
									   f_automap_udmf->y() + f_automap_udmf->h() + INPUT_SPACING);
			}
			else
			{
				remove(f_automap_udmf_label);
				remove(f_automap_udmf);
				flagsSection->add(f_automap_udmf_label);
				flagsSection->add(f_automap_udmf);

				f_automap_udmf_label->resize(f_automap->x() - TYPE_INPUT_WIDTH,
											 f_automap->y(), TYPE_INPUT_WIDTH, f_automap->h());
				f_automap_udmf->resize(f_automap->x(), f_automap->y(), f_automap->w(),
									   f_automap->h());
				f_automap_style->hide();
			}
		}
		span = UI_GetFlexSpan(*argsBox, 2, 3);
		desc->resize(span.start, desc->y(), span.width, desc->h());
		desc->label("");
	}
	else	// Doom
	{
		type->resize(x() + PANEL_INSET + TYPE_INPUT_X, type->y(), TYPE_INPUT_WIDTH, type->h());
		choose->resize(type->x() + type->w() + BUTTON_SPACING, choose->y(), CHOOSE_BUTTON_WIDTH,
					   choose->h());
		tagLengthRow->show();
		tag->type(FL_INT_INPUT);
		tag->label(TAG_LABEL);
		tag->resize(type->x(), tag->y(), TAG_WIDTH, tag->h());
		length->resize(type->x() + w() / 2 - 2 * PANEL_INSET, length->y(), TAG_WIDTH, length->h());
		length->label("Length: ");	// leave room for space
		tagLengthRow->position(tagLengthRow->x(), desc->y() + desc->h() + INPUT_SPACING);
		flagsSection->position(flagsSection->x(), tagLengthRow->y() + tagLengthRow->h() +
							   SPACING_BEFORE_FLAGS);

		actkind->hide();
		udmfActivationLabel->hide();
		udmfActivation->hide();
		desc->resize(type->x(), desc->y(), w()-78, desc->h());
		desc->label(DESC_LABEL);

		locks->hide();

		f_automap->show();
		f_automap_udmf->hide();
		f_automap_udmf_label->hide();
	}
	if (config.features.gen_types)
		gen->show();
	else
		gen->hide();

	// Recreate dynamic linedef flags from configuration
	for(const auto &btn : flagButtons)
		this->remove(btn.button.get());
	flagButtons.clear();

	int Y = flagsSection->y() + FLAGS_SECTION_HEADER_HEIGHT;
	if(!config.line_flags.empty())
	{
		// Build slots from sequential flags, supporting optional pairing (pairIndex 0/1)
		struct Slot
		{
			const lineflag_t *a = nullptr;
			const lineflag_t *b = nullptr;
		};
		std::vector<Slot> slots;
		slots.reserve(config.line_flags.size());
		for(size_t i = 0; i < config.line_flags.size(); ++i)
		{
			const lineflag_t *flag = &config.line_flags[i];
			if(loaded.levelFormat != MapFormat::udmf && flag->isUDMF)
				continue;
			if(flag->pairIndex == 0 && i + 1 < config.line_flags.size() && config.line_flags[i + 1].pairIndex == 1)
			{
				Slot s;
				s.a = flag;
				s.b = &config.line_flags[i + 1];
				slots.push_back(s);
				++i; // consume the pair
			}
			else
			{
				Slot s;
				if(flag->pairIndex == 1)
					s.b = flag;
				else
					s.a = flag;
				slots.push_back(s);
			}
		}

		const int FW = 110;
		const int leftX = flagsSection->x() + 28;
		const int rightX = flagsSection->x() + flagsSection->w() - 120;
		const int rowH = 19;

		const int total = (int)slots.size();
		const int leftCount = (total + 1) / 2; // ceil to make columns as even as possible

		int yLeft = Y;
		int yRight = Y;

		flagsSection->begin();
		for(int idx = 0; idx < total; ++idx)
		{
			const Slot &s = slots[idx];
			const bool onLeft = idx < leftCount;
			const int baseX = onLeft ? leftX : rightX;
			int &curY = onLeft ? yLeft : yRight;

			if(s.a)
			{
				LineFlagButton fb;
				fb.button = std::make_unique<Fl_Check_Button>(baseX, curY + 2, FW, 20, s.a->label.c_str());
				fb.button->labelsize(12);
				fb.data = std::make_unique<line_flag_CB_data_c>(this, s.a->isUDMF, s.a->value);
				fb.button->callback(flags_callback, fb.data.get());
				fb.info = s.a;
				flagButtons.push_back(std::move(fb));
			}
			if(s.b)
			{
				LineFlagButton fb2;
				fb2.button = std::make_unique<Fl_Check_Button>(baseX + 16, curY + 2, FW, 20, s.b->label.c_str());
				fb2.button->labelsize(12);
				fb2.data = std::make_unique<line_flag_CB_data_c>(this, s.b->isUDMF, s.b->value);
				fb2.button->callback(flags_callback, fb2.data.get());
				fb2.info = s.b;
				flagButtons.push_back(std::move(fb2));
			}
			curY += rowH;
		}
		flagsSection->end();

		Y = (yLeft > yRight ? yLeft : yRight) + 29;
	}
	else
	{
		// keep some spacing if no flags defined
		Y += 29;
	}
	flagsSection->size(flagsSection->w(), Y - flagsSection->y());

	// Reposition side boxes under the generated flags
	front->Fl_Widget::position(front->x(), Y);
	Y += front->h() + 14;
	back->Fl_Widget::position(back->x(), Y);
	front->redraw();
	back->redraw();

	// Show Hexen/UDMF args when needed
	if (loaded.levelFormat != MapFormat::doom)
		argsBox->show();
	else
		argsBox->hide();

	redraw();
}

//--- editor settings ---
// vi:ts=4:sw=4:noexpandtab
