/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D   A S S O C I A T E S   **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Part of the TILE Library                 *
 *                                                                         *
 *                    File Name : TILE.H                                   *
 *                                                                         *
 *                   Programmer : Barry W. Green                           *
 *                                                                         *
 *                   Start Date : February 2, 1995                         *
 *                                                                         *
 *                  Last Update : February 2, 1995 [BWG]                   *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef TILE_H
#define TILE_H

#include <stdint.h>

#include "hal/endian.h"

// An icon set (template) file starts with this header. It is used where the
// file lies in memory, so the fields are little-endian and have no alignment.
typedef struct {
	le_int16 Width;			// Width of icons (pixels).
	le_int16 Height;			// Height of icons (pixels).
	le_int16 Count;			// Number of (logical) icons in this set.
	le_int16 Allocated;		// Was this iconset allocated?
#ifndef TD
	le_int16 MapWidth;		// Width of map (in icons).
	le_int16 MapHeight;		// Height of map (in icons).
#endif
	le_int32 Size;				// Size of entire iconset memory block.
	le_int32 Icons;			// Offset from buffer start to icon data.
//	unsigned char * Icons;	// Offset from buffer start to icon data.
	le_int32 Palettes;		// Offset from buffer start to palette data.
	le_int32 Remaps;			// Offset from buffer start to remap index data.
	le_int32 TransFlag;		// Offset for transparency flag table.
#ifndef TD
	le_int32 ColorMap;		// Offset for color control value table.
#endif
	le_int32 Map;				// Icon map offset (if present).
//	unsigned char * Map;				// Icon map offset (if present).
} IControl_Type;


inline void *Get_Icon_Set_Map(void const *iconset)
{
	if(iconset)
		return (char *)iconset + ((IControl_Type *)iconset)->Map;
	return NULL;
}

#endif //TILE_H

