// Every hairstyle cut for the avatar's gender in the character creator's Hair list, on every face
// (docs/character-creator.md; the sites are in recomp/avatar_hair.py).
#pragma once
#include <stdint.h>
#include "cpu.h"

// 1 when ITM_AvatarHairList's row is cut for the gender of the base face (0 to 13); 0 for a story character's row.
int avatar_hair_listed(uint32_t face, uint32_t row);

// Entry of the AvtChrID reader (main+0x54674c, x0 = the row handle, its first word the row). While the creator is up, a row
// listed for the creator's face answers that face in x0, so the creator's readers count it as the face's own; 1 then, and the
// reader returns at once. 0 leaves the reader to run.
int avatar_hair_avt(Cpu *c);

// Entry of the grid widget's "set the cursor to an item" (main+0x5ac570: grid in x0, item in w1, scroll flag in w2). For the
// creator's Hair grid a flag of 0 becomes 1, so an item past the first page scrolls into view.
void avatar_hair_setcursor(Cpu *c);
