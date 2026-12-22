//------------------------------------------------------------------------
//  SECTOR SUBDIVISION
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2026      Ioan Chera
//  Copyright (C) 2006-2020 Andrew Apted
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

#include <algorithm>

#include "e_basis.h"
#include "e_hover.h"
#include "LineDef.h"
#include "m_game.h"
#include "r_subdiv.h"
#include "Sector.h"
#include "SideDef.h"
#include "Thing.h"
#include "Vertex.h"


/* This file contains code for subdividing map sectors into a set
   of polygons, and also the logic for caching these subdivisions
   and rebuilding them whenever necessary.
*/


void sector_subdivision_c::Clear()
{
	polygons.clear();
}


void sector_subdivision_c::AddPolygon(float lx1, float lx2, float low_y,
	float hx1, float hx2, float high_y)
{
	// determine if low or high are a single vertex
	bool l_single = fabs(lx2 - lx1) < 0.2;
	bool h_single = fabs(hx2 - hx1) < 0.2;

	// skip a degenerate polygon
	if (l_single && h_single)
		return;

	sector_polygon_t poly;

	poly.count = (l_single || h_single) ? 3 : 4;

	// add vertices in clockwise order
	int pos = 0;

	poly.mx[pos] = lx1;
	poly.my[pos] = low_y;
	pos++;

	poly.mx[pos] = hx1;
	poly.my[pos] = high_y;
	pos++;

	if (! h_single)
	{
		poly.mx[pos] = hx2;
		poly.my[pos] = high_y;
		pos++;
	}

	if (! l_single)
	{
		poly.mx[pos] = lx2;
		poly.my[pos] = low_y;
		pos++;
	}

	polygons.push_back(poly);
}


// this represents a segment of a linedef bounding a sector.
struct sector_edge_t
{
	const LineDef * line;

	// coordinates of line, possibly flipped.
	// we always have: y1 <= y2.
	int x1, y1;
	int x2, y2;

	// has the line been flipped (coordinates were swapped) ?
	short flipped;

	// what side this edge faces (SIDE_LEFT or SIDE_RIGHT)
	Side side;

	// comparison for CMP_X
	float cmp_x;

	float CalcX(float y) const
	{
		return static_cast<float>(x1) + static_cast<float>(x2 - x1) * (float)(y - static_cast<float>(y1)) / (float)(static_cast<float>(y2) - static_cast<float>(y1));
	}

	struct CMP_Y
	{
		inline bool operator() (const sector_edge_t &A, const sector_edge_t& B) const
		{
			// NULL not allowed here

			return A.y1 < B.y1;
		}
	};

	struct CMP_X
	{
		inline bool operator() (const sector_edge_t *A, const sector_edge_t *B) const
		{
			// NULL is always > than a valid pointer

			if (A == NULL)
				return false;

			if (B == NULL)
				return true;

			return A->cmp_x < B->cmp_x;
		}
	};
};

//
// Update
//
void sector_info_cache_c::Update()
{
   if (total != inst.level.numSectors())
   {
	   total = inst.level.numSectors();

	   infos.resize((size_t) total);

	   Rebuild();
   }
}

void sector_info_cache_c::Rebuild()
{
	int sec;

	for (sec = 0 ; sec < total ; sec++)
	{
		const auto S = inst.level.sectors[sec];

		infos[sec].Clear();
		infos[sec].floors.f_plane.Init(static_cast<float>(S->floorh));
		infos[sec].floors.c_plane.Init(static_cast<float>(S->ceilh));
	}

	for (int n = 0 ; n < inst.level.numLinedefs(); n++)
	{
		const auto L = inst.level.linedefs[n];

		CheckBoom242(*L.get(), n);
		CheckExtraFloor(L.get(), n);
		CheckLineSlope(L.get());

		for (int side = 0 ; side < 2 ; side++)
		{
			int sd_num = side ? L->left : L->right;
			if (sd_num < 0)
				continue;

			sec = inst.level.sidedefs[sd_num]->sector;

			sector_extra_info_t& info = infos[sec];

			info.AddLine(n);

			info.AddVertex(&inst.level.getStart(*L));
			info.AddVertex(&inst.level.getEnd(*L));
		}
	}

	for (const auto &thing : inst.level.things)
	{
		CheckSlopeThing(thing.get());
	}
	for (const auto &thing : inst.level.things)
	{
		CheckSlopeCopyThing(thing.get());
	}
	CheckSlopeVertices();

	for (const auto &linedef : inst.level.linedefs)
	{
		CheckPlaneCopy(linedef.get());
	}
}

void sector_info_cache_c::CheckBoom242(const LineDef &L, int ld_num)
{
	const linetype_t &type = inst.conf.getLineType(L.type);
	const auto *simpleInfo = std::get_if<linetype_t::SimpleInfo>(&type.specialHandling);
	if(!simpleInfo || *simpleInfo != linetype_t::SimpleInfo::fakeHeights)
		return;

	// get the first tag
	SpecialTagInfo tagInfo{};
	if(!getSpecialTagInfo(ObjType::linedefs, ld_num, L.type, &L, inst.conf, tagInfo) ||
	   tagInfo.numtags <= 0 || tagInfo.tags[0] <= 0)
	{
		return;
	}

	if (L.right < 0)
		return;

	int tag = tagInfo.tags[0];

	int dummy_sec = inst.level.getRight(L)->sector;

	for (int n = 0 ; n < inst.level.numSectors(); n++)
	{
		if (inst.level.sectors[n]->tags.contains(tag))
			infos[n].floors.heightsec = dummy_sec;
	}
}

void sector_info_cache_c::CheckExtraFloor(const LineDef *L, int ld_num)
{
	if (L->arg1 <= 0 || L->right < 0)
		return;

	int flags = -1;
	int sec_tag = L->arg1;

	const linetype_t &type = inst.conf.getLineType(L->type);
	const auto *floor3DInfo = std::get_if<linetype_t::Floor3DInfo>(&type.specialHandling);
	if(!floor3DInfo)
		return;
	if(floor3DInfo->exFloorFlags)
		flags = *floor3DInfo->exFloorFlags;
	else
	{
		flags = 0;

		if ((L->arg2 & 3) == 0)
			flags |= EXFL_VAVOOM;

		if (L->arg3 & 8)  flags |= EXFL_TOP;
		if (L->arg3 & 16) flags |= EXFL_UPPER;
		if (L->arg3 & 32) flags |= EXFL_LOWER;

		if ((L->arg2 & 8) == 0)
			sec_tag |= (L->arg5 << 8);
	}

	if (flags < 0)
		return;

	extrafloor_c EF;

	EF.ld = ld_num;
	EF.sd = L->right;
	EF.flags = flags;

	// find all matching sectors
	for (int n = 0 ; n < inst.level.numSectors(); n++)
	{
		if (inst.level.sectors[n]->tags.contains(sec_tag))
			infos[n].floors.floors.push_back(EF);
	}
}

void sector_info_cache_c::CheckLineSlope(const LineDef *L)
{
	const linetype_t &type = inst.conf.getLineType(L->type);
	const auto *slopeInfo = std::get_if<linetype_t::SlopeInfo>(&type.specialHandling);
	if(!slopeInfo)
		return;

	auto partToNumber = [](linetype_t::SlopeInfo::Part part) {
		switch(part)
		{
			case linetype_t::SlopeInfo::Part::disabledOrParameterized:
			default:
				return 0;
			case linetype_t::SlopeInfo::Part::front:
				return 1;
			case linetype_t::SlopeInfo::Part::back:
				return 2;
		}
	};

	int p1 = partToNumber(slopeInfo->floor);
	int p2 = partToNumber(slopeInfo->ceiling);
	if(!p1 && !p2)
		PlaneAlign(L, L->arg1, L->arg2);
	else
		PlaneAlign(L, p1, p2);
}

void sector_info_cache_c::CheckPlaneCopy(const LineDef *L)
{
	const linetype_t &type = inst.conf.getLineType(L->type);
	const auto *copyInfo = std::get_if<linetype_t::SlopeCopyInfo>(&type.specialHandling);
	if(!copyInfo)
		return;
	switch(*copyInfo)
	{
		case linetype_t::SlopeCopyInfo::floor:
			PlaneCopy(L, L->arg1, 0, 0, 0, 0);
			break;
		case linetype_t::SlopeCopyInfo::ceiling:
			PlaneCopy(L, 0, L->arg1, 0, 0, 0);
			break;
		case linetype_t::SlopeCopyInfo::both:
			PlaneCopy(L, L->arg1, L->arg1, 0, 0, 0);
			break;
		case linetype_t::SlopeCopyInfo::parameterized:
			PlaneCopy(L, L->arg1, L->arg2, L->arg3, L->arg4, L->arg5);
			break;
	}
}

void sector_info_cache_c::CheckSlopeThing(const Thing *T)
{
	if (inst.loaded.levelFormat != MapFormat::doom && (inst.conf.features.slopes & 16))
	{
		switch (T->type)
		{
		// TODO 1500, 1501 Vavoom style
		// TODO 1504, 1505 Vertex height (triangle sectors)
		// TODO 9500, 9501 Line slope things

		case 9502: PlaneTiltByThing(T, 0); break;
		case 9503: PlaneTiltByThing(T, 1); break;
		default: break;
		}
	}
}

void sector_info_cache_c::CheckSlopeVertices()
{
	if(inst.loaded.levelFormat != MapFormat::udmf || !inst.conf.features.udmf_vertex_slopes)
		return;

	struct SectorInfo
	{
		void addVertex(int index)
		{
			if(numvertices >= 4)
				return;
			for(int i = 0; i < numvertices; ++i)
				if(vertices[i] == index)
					return;
			if(++numvertices <= 3)
				vertices[numvertices - 1] = index;
		}

		int numvertices = 0;
		int vertices[3] = {};
	};

	std::vector<SectorInfo> sectorInfos;
	sectorInfos.resize(inst.level.numSectors());

	for(const auto &L : inst.level.linedefs)
	{
		int sector = inst.level.getSectorID(*L, Side::right);
		if(sector >= 0 && sector < inst.level.numSectors())
		{
			sectorInfos[sector].addVertex(L->start);
			sectorInfos[sector].addVertex(L->end);
		}
		sector = inst.level.getSectorID(*L, Side::left);
		if(sector >= 0 && sector < inst.level.numSectors())
		{
			sectorInfos[sector].addVertex(L->start);
			sectorInfos[sector].addVertex(L->end);
		}
	}
	for(int i = 0; i < inst.level.numSectors(); ++i)
	{
		if(sectorInfos[i].numvertices != 3)
			continue;
		double zf[3];
		double zc[3];
		bool slopedfloor = false, slopedceiling = false;
		const auto &S = inst.level.sectors[i];
		const Vertex *v[3] = {};
		for(int j = 0; j < 3; ++j)
		{
			v[j] = inst.level.vertices[sectorInfos[i].vertices[j]].get();

			if(v[j]->zfloor.has_value())
			{
				slopedfloor = true;
				zf[j] = *v[j]->zfloor;
			}
			else
				zf[j] = S->floorh;
			if(v[j]->zceiling.has_value())
			{
				slopedceiling = true;
				zc[j] = *v[j]->zceiling;
			}
			else
				zc[j] = S->ceilh;
		}
		struct WorkSet
		{
			const bool &sloped;
			const double *zs;
			slope_plane_c sector_3dfloors_c::*plane;
		} wss[2] = { { slopedfloor, zf, &sector_3dfloors_c::f_plane },
			{ slopedceiling, zc, &sector_3dfloors_c::c_plane } };
		for(WorkSet &ws : wss)
		{
			if(!ws.sloped)
				continue;
			// Cramer's rule
			/*
			 xm * x1 + ym * y1 + zadd = z1
			 xm * x2 + ym * y2 + zadd = z2
			 xm * x3 + ym * y3 + zadd = z3
			 */
			const double det = v[0]->xf * v[1]->yf + v[1]->xf * v[2]->yf +
					v[2]->xf * v[0]->yf - v[2]->xf * v[1]->yf - v[0]->xf * v[2]->yf -
					v[1]->xf * v[0]->yf;
			if(!det)
				continue;
			(infos[i].floors.*ws.plane).sloped = true;
			const double detx = ws.zs[0] * v[1]->yf + ws.zs[1] * v[2]->yf + ws.zs[2] * v[0]->yf -
					ws.zs[2] * v[1]->yf - ws.zs[0] * v[2]->yf - ws.zs[1] * v[0]->yf;
			(infos[i].floors.*ws.plane).xm = static_cast<float>(detx / det);
			const double dety = v[0]->xf * ws.zs[1] + v[1]->xf * ws.zs[2] +
					v[2]->xf * ws.zs[0] - v[2]->xf * ws.zs[1] - v[0]->xf * ws.zs[2] -
					v[1]->xf * ws.zs[0];
			(infos[i].floors.*ws.plane).ym = static_cast<float>(dety / det);
			const double detz = v[0]->xf * v[1]->yf * ws.zs[2] + v[1]->xf * v[2]->yf * ws.zs[0] +
					v[2]->xf * v[0]->yf * ws.zs[1] - v[2]->xf * v[1]->yf * ws.zs[0] -
					v[0]->xf * v[2]->yf * ws.zs[1] - v[1]->xf * v[0]->yf * ws.zs[2];
			(infos[i].floors.*ws.plane).zadd = static_cast<float>(detz / det);
		}
	}
}

void sector_info_cache_c::CheckSlopeCopyThing(const Thing *T)
{
	if (inst.loaded.levelFormat != MapFormat::doom && (inst.conf.features.slopes & 16))
	{
		switch (T->type)
		{
		case 9510: PlaneCopyFromThing(T, 0); break;
		case 9511: PlaneCopyFromThing(T, 1); break;
		default: break;
		}
	}
}

void sector_info_cache_c::PlaneAlign(const LineDef *L, int floor_mode, int ceil_mode)
{
	if (L->left < 0 || L->right < 0)
		return;

	// support undocumented special case from ZDoom
	if (ceil_mode == 0 && (floor_mode & 0x0C) != 0)
		ceil_mode = (floor_mode >> 2);

	switch (floor_mode & 3)
	{
	case 1: PlaneAlignPart(L, Side::right, 0 /* floor */); break;
	case 2: PlaneAlignPart(L, Side::left,  0); break;
	default: break;
	}

	switch (ceil_mode & 3)
	{
	case 1: PlaneAlignPart(L, Side::right, 1 /* ceil */); break;
	case 2: PlaneAlignPart(L, Side::left,  1); break;
	default: break;
	}
}

void sector_info_cache_c::PlaneAlignPart(const LineDef *L, Side side, int plane)
{
	int sec_num = inst.level.getSectorID(*L, side);
	const auto front = inst.level.sectors[inst.level.getSectorID(*L, side)];
	const auto back  = inst.level.sectors[inst.level.getSectorID(*L, -side)];

	// find a vertex belonging to sector and is far from the line
	const Vertex *v = NULL;
	double best_dist = 0.1;

	double lx1 = inst.level.getStart(*L).x();
	double ly1 = inst.level.getStart(*L).y();
	double lx2 = inst.level.getEnd(*L).x();
	double ly2 = inst.level.getEnd(*L).y();

	if (side == Side::left)
	{
		std::swap(lx1, lx2);
		std::swap(ly1, ly2);
	}

	for (const auto &L2 : inst.level.linedefs)
	{
		if (inst.level.touchesSector(*L2, sec_num))
		{
			for (int pass = 0 ; pass < 2 ; pass++)
			{
				const Vertex *v2 = pass ? &inst.level.getEnd(*L2) : &inst.level.getStart(*L2);
				double dist = PerpDist(v2->xy(), v2double_t{ lx1,ly1 }, v2double_t{ lx2, ly2 });

				if (dist > best_dist)
				{
					v = v2;
					best_dist = dist;
				}
			}
		}
	}

	if (v == NULL)
		return;

	// compute point at 90 degrees to the linedef
	double ldx = (ly2 - ly1);
	double ldy = (lx1 - lx2);
	double ldh = hypot(ldx, ldy);

	double vx = lx1 + ldx * best_dist / ldh;
	double vy = ly1 + ldy * best_dist / ldh;

	if (plane > 0)
	{   // ceiling
		SlopeFromLine(infos[sec_num].floors.c_plane,
			lx1, ly1, back->ceilh, vx, vy, front->ceilh);
	}
	else
	{   // floor
		SlopeFromLine(infos[sec_num].floors.f_plane,
			lx1, ly1, back->floorh, vx, vy, front->floorh);
	}
}

void sector_info_cache_c::PlaneCopy(const LineDef *L, int f1_tag, int c1_tag, int f2_tag, int c2_tag, int share)
{
	for (int n = 0 ; n < inst.level.numSectors(); n++)
	{
		if (f1_tag > 0 && inst.level.sectors[n]->tags.contains(f1_tag) && inst.level.getRight(*L))
		{
			infos[inst.level.getRight(*L)->sector].floors.f_plane.Copy(infos[n].floors.f_plane);
			f1_tag = 0;
		}
		if (c1_tag > 0 && inst.level.sectors[n]->tags.contains(c1_tag) && inst.level.getRight(*L))
		{
			infos[inst.level.getRight(*L)->sector].floors.c_plane.Copy(infos[n].floors.c_plane);
			c1_tag = 0;
		}

		if (f2_tag > 0 && inst.level.sectors[n]->tags.contains(f2_tag) && inst.level.getLeft(*L))
		{
			infos[inst.level.getLeft(*L)->sector].floors.f_plane.Copy(infos[n].floors.f_plane);
			f2_tag = 0;
		}
		if (c2_tag > 0 && inst.level.sectors[n]->tags.contains(c2_tag) && inst.level.getLeft(*L))
		{
			infos[inst.level.getLeft(*L)->sector].floors.c_plane.Copy(infos[n].floors.c_plane);
			c2_tag = 0;
		}
	}

	if (L->left >= 0 && L->right >= 0)
	{
		int front_sec = inst.level.getRight(*L)->sector;
		int  back_sec = inst.level.getLeft(*L)->sector;

		switch (share & 3)
		{
		case 1: infos[ back_sec].floors.f_plane.Copy(infos[front_sec].floors.f_plane); break;
		case 2: infos[front_sec].floors.f_plane.Copy(infos[ back_sec].floors.f_plane); break;
		default: break;
		}

		switch (share & 12)
		{
		case 4: infos[ back_sec].floors.c_plane.Copy(infos[front_sec].floors.c_plane); break;
		case 8: infos[front_sec].floors.c_plane.Copy(infos[ back_sec].floors.c_plane); break;
		default: break;
		}
	}
}

void sector_info_cache_c::PlaneCopyFromThing(const Thing *T, int plane)
{
	if (T->arg1 == 0)
		return;

	// find sector containing the thing
	Objid o = hover::getNearestSector(inst.level, T->xy());

	if (!o.valid())
		return;

	for (int n = 0 ; n < inst.level.numSectors(); n++)
	{
		if (inst.level.sectors[n]->tags.contains(T->arg1))
		{
			if (plane > 0)
				infos[o.num].floors.c_plane.Copy(infos[n].floors.c_plane);
			else
				infos[o.num].floors.f_plane.Copy(infos[n].floors.f_plane);

			return;
		}
	}
}

void sector_info_cache_c::PlaneTiltByThing(const Thing *T, int plane)
{
	double tx = T->x();
	double ty = T->y();

	// find sector containing the thing
	Objid o = hover::getNearestSector(inst.level, { tx, ty });

	if (!o.valid())
		return;

	sector_3dfloors_c *ex = &infos[o.num].floors;

	double tz = ex->PlaneZ(plane ? -1 : +1, tx, ty) + T->h();

	// vector for direction of thing
	double tdx = cos(T->angle * M_PI / 180.0);
	double tdy = sin(T->angle * M_PI / 180.0);

	// get slope angle.
	// when arg1 < 90, a point on plane in front of thing has lower Z.
	int slope_ang = T->arg1 - 90;
	slope_ang = clamp(-89, slope_ang, 89);

	double az = sin(slope_ang * M_PI / 180.0);

	// FIXME support tilting an existing slope
#if 1
	tdx *= 128.0;
	tdy *= 128.0;
	az  *= 128.0;

	if (plane > 0)
		SlopeFromLine(ex->c_plane, tx,ty,tz, tx+tdx, ty+tdy, tz+az);
	else
		SlopeFromLine(ex->f_plane, tx,ty,tz, tx+tdx, ty+tdy, tz+az);
#else
	// get normal of existing plane
	double nx, ny, nz;
	if (plane == 0)
	{
		ex->f_plane.GetNormal(nx, ny, nz);
	}
	else
	{
		ex->c_plane.GetNormal(nx, ny, nz);
		nx = -nx; ny = -ny; nz = -nz;
	}
#endif
}

void sector_info_cache_c::SlopeFromLine(slope_plane_c& pl, double x1, double y1, double z1,
		double x2, double y2, double z2)
{
	double dx = x2 - x1;
	double dy = y2 - y1;
	double dz = z2 - z1;

	if (fabs(dz) < 0.5)
		return;

	// make (dx dy) be a unit vector
	double dlen = hypot(dx, dy);
	dx /= dlen;
	dy /= dlen;

	// we want SlopeZ() to compute z1 at (x1 y1) and z2 at (x2 y2).
	// assume xm = (dx * A) and ym = (dy * A) and zadd = B
	// that leads to two simultaneous equations:
	//    x1 * dx * A + y1 * dy * A + B = z1
	//    x2 * dx * A + y2 * dy * A + B = z2
	// which we need to solve for A and B....

	double E = (x1 * dx + y1 * dy);
	double F = (x2 * dx + y2 * dy);

	double A = (z2 -z1) / (F - E);
	double B = z1 - A * E;

	pl.xm = static_cast<float>(dx * A);
	pl.ym = static_cast<float>(dy * A);
	pl.zadd = static_cast<float>(B);
	pl.sloped = true;
}


static void R_SubdivideSector(Instance &inst, int num, sector_extra_info_t& exinfo)
{
	if (exinfo.first_line < 0)
		return;

/* DEBUG
fprintf(stderr, "R_SubdivideSector %d\n", num);
*/

	/*** Part 1 : visit linedefs and create edges ***/

	std::vector<sector_edge_t> edgelist;

	for (int n = exinfo.first_line ; n <= exinfo.last_line ; n++)
	{
		const auto L = inst.level.linedefs[n];

		if (! inst.level.touchesSector(*L, num))
			continue;

		// ignore 2S lines with same sector on both sides
		if (inst.level.getSectorID(*L, Side::left) == inst.level.getSectorID(*L, Side::right))
			continue;

		sector_edge_t edge;

		edge.x1 = static_cast<int>(inst.level.getStart(*L).x());
		edge.y1 = static_cast<int>(inst.level.getStart(*L).y());
		edge.x2 = static_cast<int>(inst.level.getEnd(*L).x());
		edge.y2 = static_cast<int>(inst.level.getEnd(*L).y());

		// skip purely horizontal lines
		if (edge.y1 == edge.y2)
			continue;

		edge.line = L.get();
		edge.flipped = 0;

		if (edge.y1 > edge.y2)
		{
			std::swap(edge.x1, edge.x2);
			std::swap(edge.y1, edge.y2);

			edge.flipped = 1;
		}

		// compute side
		bool is_right = (inst.level.getSectorID(*L, Side::right) == num);

		if (edge.flipped)
			is_right = !is_right;

		edge.side = is_right ? Side::right : Side::left;

/* DEBUG
fprintf(stderr, "Line %d  mapped coords (%d %d) .. (%d %d)  flipped:%d  sec:%d/%d\n",
	n, edge.x1, edge.y1, edge.x2, edge.y2, edge.flipped,
	L->WhatSector(SIDE_RIGHT), L->WhatSector(SIDE_LEFT));
*/

		// add the edge
		edgelist.push_back(edge);
	}

	if (edgelist.empty())
		return;

	// sort edges into vertical order (using 'y1' field)

	std::sort(edgelist.begin(), edgelist.end(), sector_edge_t::CMP_Y());


	/*** Part 2 : traverse edge list and create trapezoids ***/

	std::vector<sector_edge_t *> active_edges;

	if (edgelist.empty())
		return;

	unsigned int pos = 0;

	// this Y is minimal (guaranteed by sorting the edgelist)
	int low_y = edgelist[pos].y1;

	for (;;)
	{
		// remove old edges from active list
		for (unsigned int i = 0 ; i < active_edges.size() ; i++)
		{
			sector_edge_t *A = active_edges[i];

			if (A != NULL && A->y2 <= low_y)
				active_edges[i] = NULL;
		}

		// add new edges to active list
		for ( ; pos < edgelist.size() && edgelist[pos].y1 == low_y ; pos++)
		{
			active_edges.push_back(&edgelist[pos]);
		}

		// find next highest Y
		int high_y = (1 << 30);
		int active_num = 0;

		if (pos < edgelist.size())
			high_y = edgelist[pos].y1;

		for (unsigned int k = 0 ; k < active_edges.size() ; k++)
		{
			sector_edge_t *A = active_edges[k];

			if (A != NULL)
			{
				active_num++;

				if (A->y1 > low_y)
					high_y = std::min(high_y, A->y1);
				if (A->y2 > low_y)
					high_y = std::min(high_y, A->y2);
			}
		}

/* DEBUG
fprintf(stderr, "  active_num:%d  low_y:%d  high_y:%d\n", active_num, low_y, high_y);
*/
		if (active_num == 0)
		{
			while (pos < edgelist.size() && edgelist[pos].y1 <= low_y)
				pos++;

			// terminating condition : no more rows
			if (pos >= edgelist.size())
				break;

			low_y = edgelist[pos].y1;
			continue;
		}

		// compute a comparison X coordinate for each active edge
		float mid_y = static_cast<float>(low_y) + static_cast<float>(high_y - low_y) * 0.5f;

		for (unsigned int k = 0 ; k < active_edges.size() ; k++)
		{
			sector_edge_t *A = active_edges[k];

			if (A != NULL)
				A->cmp_x = A->CalcX(mid_y);
		}

		// sort edges horizontally
		std::sort(active_edges.begin(), active_edges.end(), sector_edge_t::CMP_X());

		// remove NULLs
		while (active_edges.size() > 0 && active_edges.back() == NULL)
			active_edges.pop_back();

		// visit pairs of edges
		for (unsigned int i = 1 ; i < active_edges.size() ; i++)
		{
			const sector_edge_t * E1 = active_edges[i - 1];
			const sector_edge_t * E2 = active_edges[i];
#if 1
			if (E1 == NULL || E2 == NULL)
				BugError("RenderSector: did not delete NULLs properly!\n");
#endif

/* DEBUG
fprintf(stderr, "E1 @ x=%1.2f side=%d  |  E2 @ x=%1.2f side=%d\n",
	E1->cmp_x, E1->side, E2->cmp_x, E2->side);
*/

			if (! (E1->side == Side::right && E2->side == Side::left))
				continue;

			// treat lines without a right side as dead
			// [ NOTE that we don't ignore them ]
			if (E1->line->right < 0) continue;
			if (E2->line->right < 0) continue;

			float lx1 = static_cast<float>(E1->CalcX(static_cast<float>(low_y)));
			float hx1 = static_cast<float>(E1->CalcX(static_cast<float>(high_y)));

			float lx2 = static_cast<float>(E2->CalcX(static_cast<float>(low_y)));
			float hx2 = static_cast<float>(E2->CalcX(static_cast<float>(high_y)));

			exinfo.sub.AddPolygon(lx1, lx2, static_cast<float>(low_y), hx1, hx2, static_cast<float>(high_y));
		}

		// ok, repeat process for next row
		low_y = high_y;
	}
}


void Instance::Subdiv_InvalidateAll() noexcept
{
	// invalidate everything
	sector_info_cache.total = -1;
}


bool Instance::Subdiv_SectorOnScreen(int num, double map_lx, double map_ly, double map_hx, double map_hy)
{
	sector_info_cache.Update();

	sector_extra_info_t& exinfo = sector_info_cache.infos[num];

	if (exinfo.bound_x1 > map_hx || exinfo.bound_x2 < map_lx ||
		exinfo.bound_y1 > map_hy || exinfo.bound_y2 < map_ly)
	{
		// sector is off-screen
		return false;
	}

	return true;
}


sector_subdivision_c *Instance::Subdiv_PolygonsForSector(int num)
{
	sector_info_cache.Update();

	sector_extra_info_t& exinfo = sector_info_cache.infos[num];

	if (! exinfo.built)
	{
		R_SubdivideSector(*this, num, exinfo);
		exinfo.built = true;
	}

	return &exinfo.sub;
}

void sector_extra_info_t::AddVertex(const Vertex *V)
{
	bound_x1 = std::min(bound_x1, V->x());
	bound_y1 = std::min(bound_y1, V->y());

	bound_x2 = std::max(bound_x2, V->x());
	bound_y2 = std::max(bound_y2, V->y());
}


//------------------------------------------------------------------------
//  3D Floor and Slope stuff
//------------------------------------------------------------------------

void sector_3dfloors_c::Clear()
{
	heightsec = -1;
	floors.clear();
	f_plane.Init(-2);
	c_plane.Init(-1);
}

void slope_plane_c::Init(float height)
{
	sloped = false;
	xm = ym = 0;
	zadd = height;
}

void slope_plane_c::Copy(const slope_plane_c& other)
{
	sloped = other.sloped;
	xm = other.xm;
	ym = other.ym;
	zadd = other.zadd;
}


sector_3dfloors_c *Instance::Subdiv_3DFloorsForSector(int num)
{
	sector_info_cache.Update();

	sector_extra_info_t& exinfo = sector_info_cache.infos[num];

	return &exinfo.floors;
}

//--- editor settings ---
// vi:ts=4:sw=4:noexpandtab
