//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2020 Ioan Chera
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

#include "Document.h"
#include "lib_adler.h"
#include "LineDef.h"
#include "Sector.h"
#include "SideDef.h"
#include "Thing.h"
#include "Vertex.h"

//
// Get number of objects based on enum
//
int Document::numObjects(ObjType type) const
{
	switch(type)
	{
	case ObjType::things:
		return numThings();
	case ObjType::linedefs:
		return numLinedefs();
	case ObjType::sidedefs:
		return numSidedefs();
	case ObjType::vertices:
		return numVertices();
	case ObjType::sectors:
		return numSectors();
	default:
		return 0;
	}
}

//------------------------------------------------------------------------
//   CHECKSUM LOGIC
//------------------------------------------------------------------------

static void ChecksumThing(crc32_c &crc, const Thing *T)
{
	crc += FFixedPoint(T->xf).raw();
	crc += FFixedPoint(T->yf).raw();
	crc += T->angle;
	crc += T->type;
	crc += T->options;
	crc += T->udmfflags;
}

static void ChecksumVertex(crc32_c &crc, const Vertex *V)
{
	crc += FFixedPoint(V->xf).raw();
	crc += FFixedPoint(V->yf).raw();
}

static void ChecksumSector(crc32_c &crc, const Sector *sector)
{
	crc += sector->floorh;
	crc += sector->ceilh;
	crc += sector->light;
	crc += sector->type;
	for(int tag : sector->tags)
		crc += tag;

	crc += sector->FloorTex();
	crc += sector->CeilTex();
}

static void ChecksumSideDef(crc32_c &crc, const SideDef *S, const Document &doc)
{
	crc += S->x_offset;
	crc += S->y_offset;

	crc += S->LowerTex();
	crc += S->MidTex();
	crc += S->UpperTex();

	ChecksumSector(crc, &doc.getSector(*S));
}

static void ChecksumLineDef(crc32_c &crc, const LineDef *L, const Document &doc)
{
	crc += L->flags;
	crc += L->udmfFlags;
	crc += L->type;
	crc += L->arg1;
	crc += L->arg2;
	crc += L->arg3;
	crc += L->arg4;
	crc += L->arg5;
	for(int lineid : L->lineids)
		crc += lineid;
	crc += L->locknumber;
	crc += static_cast<int>(L->automapstyle);

	ChecksumVertex(crc, &doc.getStart(*L));
	ChecksumVertex(crc, &doc.getEnd(*L));

	if(doc.getRight(*L))
		ChecksumSideDef(crc, doc.getRight(*L), doc);

	if(doc.getLeft(*L))
		ChecksumSideDef(crc, doc.getLeft(*L), doc);
}

//
// compute a checksum for the current level
//
void Document::getLevelChecksum(crc32_c &crc) const
{
	// the following method conveniently skips any unused vertices,
	// sidedefs and sectors.  It also adds each sector umpteen times
	// (for each line in the sector), but that should not affect the
	// validity of the final checksum.

	int i;

	for(i = 0; i < numThings(); i++)
		ChecksumThing(crc, things[i].get());

	for(i = 0; i < numLinedefs(); i++)
		ChecksumLineDef(crc, linedefs[i].get(), *this);
}

const Sector &Document::getSector(const SideDef &side) const
{
	return *sectors[side.sector];
}

int Document::getSectorID(const LineDef &line, Side side) const
{
	switch(side)
	{
	case Side::left:
		return getLeft(line) ? getLeft(line)->sector : -1;

	case Side::right:
		return getRight(line) ? getRight(line)->sector : -1;

	default:
		return -1;
	}
}

const Sector *Document::getSector(const LineDef &line, Side side) const
{
	int sid = getSectorID(line, side);
	if(isSector(sid))
		return sectors[sid].get();
	return nullptr;
}

const Vertex &Document::getStart(const LineDef &line) const
{
	return *vertices[line.start];
}

const Vertex &Document::getEnd(const LineDef &line) const
{
	return *vertices[line.end];
}

const SideDef *Document::getRight(const LineDef &line) const
{
	return line.right >= 0 ? sidedefs[line.right].get() : nullptr;
}

const SideDef *Document::getLeft(const LineDef &line) const
{
	return line.left >= 0 ? sidedefs[line.left].get() : nullptr;
}

double Document::calcLength(const LineDef &line) const
{
	double dx = getStart(line).x() - getEnd(line).x();
	double dy = getStart(line).y() - getEnd(line).y();
	return hypot(dx, dy);
}

bool Document::touchesCoord(const LineDef &line, double tx, double ty) const
{
	return getStart(line).Matches(tx, ty) || getEnd(line).Matches(tx, ty);
}

bool Document::touchesSector(const LineDef &line, int secNum) const
{
	if(line.right >= 0 && sidedefs[line.right]->sector == secNum)
		return true;
	if(line.left >= 0 && sidedefs[line.left]->sector == secNum)
		return true;
	return false;
}

bool Document::isZeroLength(const LineDef &line) const
{
	return (getStart(line).xf == getEnd(line).xf) && (getStart(line).yf == getEnd(line).yf);
}

bool Document::isSelfRef(const LineDef &line) const
{
	return (line.left >= 0) && (line.right >= 0) &&
		sidedefs[line.left]->sector == sidedefs[line.right]->sector;
}

bool Document::isHorizontal(const LineDef &line) const
{
	return (getStart(line).yf == getEnd(line).yf);
}

bool Document::isVertical(const LineDef &line) const
{
	return (getStart(line).xf == getEnd(line).xf);
}

void Document::clear()
{
	things.clear();
	vertices.clear();
	sectors.clear();
	sidedefs.clear();
	linedefs.clear();

	headerData.clear();
	behaviorData.assign(EMPTY_ACS_BINARY, EMPTY_ACS_BINARY + sizeof(EMPTY_ACS_BINARY));
	scriptsData.clear();

	basis.clear();

	// TODO: other modules
	Clipboard_ClearLocals();
}
