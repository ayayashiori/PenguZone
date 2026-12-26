/* [oldmap] world parts of a converted map: the number of a part's first triangle record (2026-12-24, grey sheets in Nuketown).
 * The records of part k+1 start where those of part k end. Nuketown's file had one part (601) with 16381 instead of 7013, behind
 * the end of the table: the game took a random triangle count from there and copied that many over the triangles of other parts.
 * ugb_parts_fix looks at the parts of one world entry before they are built and changes exactly that number of exactly that map
 * (781 parts, part 601, 16381 -> 7013), nothing else. Never a general rule: in the game's own maps the parts do not follow each
 * other, "both neighbours agree" also changed 1 sound part of Rebirth and over 50 of Verdansk (WZM-RC63, grey sheets and beams
 * there). part = 32 bytes: +8 first record, +0x16 number of records. Plain C: the phone build has the same function in tools/android/wzm_android.js. */
#ifndef UGB_PARTS_H
#define UGB_PARTS_H
#include <stdint.h>
enum { UGB_NK_PARTS = 781, UGB_NK_PART = 601, UGB_NK_WRONG = 16381, UGB_NK_RIGHT = 7013 };
/* sets: {first, count} per entry; list: 8 bytes each, +4 = index into ids; ids: part numbers; n = number of parts.
 * Returns how many numbers were corrected, last[] = part, old number, new number */
static int ugb_parts_fix(const uint32_t *sets, const uint32_t *list, const uint32_t *ids, uint8_t *parts, uint32_t entry, uint32_t n, uint32_t *last) {
    uint32_t i = sets[2 * entry], end = i + sets[2 * entry + 1]; int fixed = 0;
    if (n != UGB_NK_PARTS) return 0;                           /* not Nuketown */
    for (; i < end; i++) {
        uint32_t k = list[2 * i + 1], c, *f, a, z, want; uint8_t *p;
        if (k >= n) continue;
        c = ids[k];
        if (c != UGB_NK_PART) continue;
        p = parts + 32 * (uint64_t)c; f = (uint32_t *)(p + 8);
        a = *(uint32_t *)(p - 32 + 8); want = a + *(uint16_t *)(p - 32 + 0x16); z = *(uint32_t *)(p + 32 + 8);
        if (*f != UGB_NK_WRONG || want != UGB_NK_RIGHT || want + *(uint16_t *)(p + 0x16) != z) continue;
        last[0] = c; last[1] = *f; last[2] = want; *f = want; fixed++;
    }
    return fixed;
}
#endif
