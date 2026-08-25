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

#include "Instance.h"
#include "w_rawdef.h"
#include "w_wad.h"
#include "gtest/gtest.h"


TEST(MUdmf, LoadUDMFThenWrite)
{
	std::shared_ptr<Wad_file> wad = Wad_file::Open("wad.wad", WadOpenMode::write);
	ASSERT_TRUE(wad);
	wad->AddLevel("MAP01");
	wad->AddLump("TEXTMAP");
	wad->AddLump("ENDMAP");

	Lump_c *textmap = wad->GetLump(1);
	ASSERT_TRUE(textmap);

	textmap->Printf("namespace = \"Doom\";\n");
	textmap->Printf("thing { x = 0; y = 0; type = 100; skill1 = true; }\n");
	textmap->Printf("thing { x = 0; y = 0; angle = 0; type = 100; skill2 = true; }\n");
	textmap->Printf("thing { x = 0; y = 0; angle = 30; type = 100; skill3 = true; dormant = true; "
					" class1 = true; class3 = true; }\n");
	textmap->Printf("thing { x = 0; y = 0; type = 100; skill4 = true; single = true; "
					"coop = true; }\n");
	textmap->Printf("thing { x = 0; y = 0; type = 100; skill5 = true; standing = true; "
					"strifeally = true; translucent = true; invisible = true; }\n");
	textmap->Printf("vertex { x = 0; y = 0; }\n");
	textmap->Printf("vertex { x = 100; y = 0; }\n");
	textmap->Printf("sector { heightceiling = 100; texturefloor = \"FLAT10\"; textureceiling = \"FLAT10\"; }\n");
	textmap->Printf("sidedef { sector = 0; }\n");
	textmap->Printf("linedef { v1 = 0; v2 = 1; sidefront = 0; blocking = true; twosided = true; "
					"passuse = true; translucent = true; }\n");

	Instance inst;
	inst.loaded.levelFormat = MapFormat::udmf;
	BadCount bad = {};
	inst.UDMF_LoadLevel(0, wad.get(), inst.level, inst.loaded, bad);
	ASSERT_FALSE(bad.linedef_count);
	ASSERT_FALSE(bad.sector_refs);
	ASSERT_FALSE(bad.sidedef_refs);

	ASSERT_EQ(inst.level.numThings(), 5);
	ASSERT_EQ(inst.level.things[0]->udmfflags, MTF_UDMF_skill1);
	ASSERT_EQ(inst.level.things[0]->options, 0);
	ASSERT_EQ(inst.level.things[1]->udmfflags, 0);
	ASSERT_EQ(inst.level.things[1]->options, MTF_Easy);
	ASSERT_EQ(inst.level.things[2]->udmfflags, 0);
	ASSERT_EQ(inst.level.things[2]->options, (int)MTF_Medium |
			  (int)(MTF_Hexen_Dormant | MTF_Hexen_Fighter | MTF_Hexen_Mage));
	ASSERT_EQ(inst.level.things[3]->udmfflags, 0);
	ASSERT_EQ(inst.level.things[3]->options, (int)MTF_Hard |
			  (int)(MTF_Hexen_SP | MTF_Hexen_COOP));
	ASSERT_EQ(inst.level.things[4]->udmfflags, MTF_UDMF_skill5);
	ASSERT_EQ(inst.level.things[4]->options, MTF_Hexen_Standing | MTF_Hexen_StrifeAlly |
			  MTF_Hexen_Translucent | MTF_Hexen_Invisible);

	ASSERT_EQ(inst.level.numSectors(), 1);
	ASSERT_EQ(inst.level.sectors[0]->floorh, 0);
	ASSERT_EQ(inst.level.sectors[0]->ceilh, 100);

	ASSERT_EQ(inst.level.numLinedefs(), 1);
	ASSERT_EQ(inst.level.linedefs[0]->lineids.main(), -1);
	ASSERT_EQ(inst.level.linedefs[0]->flags, MLF_Blocking | MLF_TwoSided);
	ASSERT_EQ(inst.level.linedefs[0]->udmfFlags, MLF_UDMF_passuse | MLF_UDMF_translucent);

	// Now write it
	inst.UDMF_SaveLevel(inst.loaded, *wad);
	ASSERT_EQ(wad->NumLumps(), 5);
	Lump_c *outTextmap = wad->GetLump(3);
	ASSERT_TRUE(outTextmap);

	std::string data(outTextmap->getData().begin(), outTextmap->getData().end());
	ASSERT_EQ(data, R"DATA(namespace = "Doom";

thing // 0
{
x = 0;
y = 0;
type = 100;
skill1 = true;
}

thing // 1
{
x = 0;
y = 0;
type = 100;
skill2 = true;
}

thing // 2
{
x = 0;
y = 0;
angle = 30;
type = 100;
skill3 = true;
dormant = true;
class1 = true;
class3 = true;
}

thing // 3
{
x = 0;
y = 0;
type = 100;
skill4 = true;
single = true;
coop = true;
}

thing // 4
{
x = 0;
y = 0;
type = 100;
translucent = true;
invisible = true;
strifeally = true;
standing = true;
skill5 = true;
}

vertex // 0
{
x = 0;
y = 0;
}

vertex // 1
{
x = 100;
y = 0;
}

sector // 0
{
heightceiling = 100;
texturefloor = "FLAT10";
textureceiling = "FLAT10";
}

sidedef // 0
{
sector = 0;
}

linedef // 0
{
v1 = 0;
v2 = 1;
sidefront = 0;
blocking = true;
twosided = true;
passuse = true;
translucent = true;
}

)DATA");
}


TEST(MUdmf, UseUDMFPassUseIfConfigured)
{
	std::shared_ptr<Wad_file> wad = Wad_file::Open("wad.wad", WadOpenMode::write);
	ASSERT_TRUE(wad);
	wad->AddLevel("MAP01");
	wad->AddLump("TEXTMAP");
	wad->AddLump("ENDMAP");

	Lump_c *textmap = wad->GetLump(1);
	ASSERT_TRUE(textmap);

	textmap->Printf("namespace = \"Doom\";\n");
	textmap->Printf("vertex { x = 0; y = 0; }\n");
	textmap->Printf("vertex { x = 100; y = 0; }\n");
	textmap->Printf("vertex { x = 100; y = 100; }\n");
	textmap->Printf("sector { texturefloor = \"FLAT10\"; textureceiling = \"FLAT10\"; }\n");
	textmap->Printf("sidedef { sector = 0; }\n");
	textmap->Printf("linedef { v1 = 0; v2 = 1; sidefront = 0; passuse = true; }\n");
	textmap->Printf("linedef { v1 = 1; v2 = 2; sidefront = 0; passuse = false; }\n");

	Instance inst;
	inst.loaded.levelFormat = MapFormat::udmf;
	inst.conf.features.pass_through = 1;
	BadCount bad = {};
	inst.UDMF_LoadLevel(0, wad.get(), inst.level, inst.loaded, bad);
	ASSERT_FALSE(bad.linedef_count);
	ASSERT_FALSE(bad.sector_refs);
	ASSERT_FALSE(bad.sidedef_refs);

	ASSERT_EQ(inst.level.numLinedefs(), 2);
	ASSERT_EQ(inst.level.linedefs[0]->flags, MLF_Boom_PassThru);
	ASSERT_EQ(inst.level.linedefs[1]->flags, 0);

	inst.level.linedefs[0]->udmfFlags |= MLF_UDMF_passuse;	// test that it won't get written twice
	inst.level.linedefs[1]->udmfFlags |= MLF_UDMF_passuse;	// or even used at all

	inst.UDMF_SaveLevel(inst.loaded, *wad);
	ASSERT_EQ(wad->NumLumps(), 5);
	Lump_c *outTextmap = wad->GetLump(3);
	ASSERT_TRUE(outTextmap);

	static const char ending[] = R"DATA(linedef // 0
{
v1 = 0;
v2 = 1;
sidefront = 0;
passuse = true;
}

linedef // 1
{
v1 = 1;
v2 = 2;
sidefront = 0;
}

)DATA";

	std::string data(outTextmap->getData().begin(), outTextmap->getData().end());
	ASSERT_EQ(data.find(ending), data.length() - strlen(ending));
}
