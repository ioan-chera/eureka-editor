//------------------------------------------------------------------------
//  LINEDEF PANEL
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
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

#ifndef __EUREKA_UI_LINEDEF_H__
#define __EUREKA_UI_LINEDEF_H__

#include "e_cutpaste.h"
#include "ui_panelinput.h"

class Fl_Flex;
class UI_ArgField;
class UI_ArgsBox;
class UI_DynIntInput;
struct LoadingData;
struct lineflag_t; // forward declaration

class UI_LineBox : public MapItemBox
{
private:

	struct UDMFActivation
	{
		unsigned flag;
		const char *label;
		char letter;
	};

	struct UDMFAutomapFlag
	{
		unsigned flag;
		bool isUDMF;
		const char *label;
		const char *shortLabel;
	};

	UI_DynInput  *type;
	Fl_Button    *choose;
	Fl_Button    *gen;

	std::vector<UDMFActivation> udmfActivations;
	std::vector<Fl_Menu_Item>   udmfActivationItems;

	Fl_Output    *desc;
	Fl_Box *udmfActivationLabel;
	Fl_Menu_Button *udmfActivation;
	Fl_Choice    *actkind;

	Fl_Group *tagLengthRow;
	UI_DynIntInput *length;
	UI_DynIntInput *tag;

	UI_ArgsBox *argsBox;

	UI_ArgField *locks;

	UI_SideBox *front;
	UI_SideBox *back;

	// Flags
	Fl_Group *flagsSection;
	Fl_Choice *f_automap;
	Fl_Choice *f_automap_style;

	std::vector<UDMFAutomapFlag> f_automap_udmf_flags;
	std::vector<Fl_Menu_Item> f_automap_udmf_menu_items;
	Fl_Box *f_automap_udmf_label;
	Fl_Menu_Button *f_automap_udmf;

	// Dynamic linedef flags (configured via .ugh)
	struct LineFlagButton
	{
		std::unique_ptr<Fl_Check_Button> button;
		std::unique_ptr<class line_flag_CB_data_c> data;
		const struct lineflag_t *info;
	};
	std::vector<LineFlagButton> flagButtons;

public:
	UI_LineBox(Instance &inst, int X, int Y, int W, int H, const char *label = nullptr);

	// call this if the linedef was externally changed.
	// -1 means "all fields"
	void UpdateField() override;

	// call this is the linedef's sides were externally modified.
	void UpdateSides();

	void UpdateTotal(const Document &doc) noexcept override;

	// see ui_window.h for description of these two methods
	bool ClipboardOp(EditCommand op);
	void BrowsedItem(BrowserMode kind, int number, const char *name, int e_state);

	void UnselectPics() override;

	void UpdateGameInfo(const LoadingData &loaded, const ConfigData &config) override;

	void checkDirtyFields()
	{
		mFixUp.checkDirtyFields();
	}

private:
	struct CompoundFlags
	{
		int classic;
		unsigned udmf;
	};

	int getActivationCount() const;
	const char *getActivationMenuString() const;

	void CalcLength();

	CompoundFlags CalcFlags() const;
	void FlagsFromInt(int flags, unsigned udmfflags);

	void CB_Copy(int uiparts);
	void CB_Paste(int uiparts, StringID new_tex);

	void SetTexture(const char *tex_name, int e_state, int uiparts);
	void SetTexOnLine(EditOperation &op, int ld, StringID new_tex, int e_state, int parts);
	void SetLineType(int new_type);

	int SolidMask(const LineDef *L, Side side) const;

	void checkSidesDirtyFields();

	static void    type_callback(Fl_Widget *, void *);
	static void dyntype_callback(Fl_Widget *, void *);

	static void    tag_callback(Fl_Widget *, void *);
	static void  flags_callback(Fl_Widget *, void *);
	void argsCallback(int index, int value);
	static void length_callback(Fl_Widget *, void *);
	static void button_callback(Fl_Widget *, void *);
	static void   lock_callback(Fl_Widget *, void *);

	static void udmfActivation_callback(Fl_Widget *, void *);
	static void udmfAutomap_callback(Fl_Widget *, void *);
	static void udmfAutomapStyle_callback(Fl_Widget *, void *);
};

#endif  /* __EUREKA_UI_LINEDEF_H__ */

//--- editor settings ---
// vi:ts=4:sw=4:noexpandtab
