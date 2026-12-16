#pragma once
// Locate the generic Pixie patches in a loaded Spotify executable by code shape, with no target
// profile, UUID or address: the same four patches `build_eevee_9192.py --generic` writes into an IPA.
// Each finder mirrors its Python tool exactly:
//   Offline access default  tools/patch_offline_access_default.py
//   Offline Backup default  tools/patch_offline_backup_default.py
//   key request mode        tools/patch_key_request_mode.py (windows: tools/key_request_shapes.json)
//   restriction guard       tools/patch_native_restrictions.py
// Pure functions over bytes the caller can read; nothing here writes memory. Offsets count from the
// Mach-O header, which is where __TEXT starts both in the file and in memory.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "RestrictionSetterShape.h"
#include "KeyRequestShapes.h"

typedef struct {
    const uint8_t *base;   // Mach-O header (start of __TEXT)
    size_t textSize;       // file-backed __TEXT
    size_t commandsEnd;    // end of the load commands
    size_t firstSection;   // lowest section file offset in the image
    size_t tailStart;      // end of the last __TEXT section
    size_t codeOffset, codeSize; // __TEXT,__text
} SAPJBImage;

enum { SAPJBMaxSites = 8, SAPJBMaxBytes = 48 };
typedef struct {
    size_t offset;
    uint32_t size;
    unsigned phase; // payloads (0) before the branches that reach them (1)
    uint8_t before[SAPJBMaxBytes], after[SAPJBMaxBytes];
} SAPJBSite;
typedef struct {
    bool found;            // the shape matched and its sites are below
    bool alreadyApplied;   // the code already carries the patch
    char reason[160];
    unsigned count;
    SAPJBSite sites[SAPJBMaxSites];
} SAPJBShapeResult;

static inline uint32_t SAPJBWord(const uint8_t *bytes, size_t offset) {
    uint32_t word; memcpy(&word, bytes + offset, 4); return word;
}
static inline void SAPJBAddWord(SAPJBShapeResult *r, size_t offset, uint32_t before, uint32_t after) {
    if (r->count >= SAPJBMaxSites) return;
    SAPJBSite *s = r->sites + r->count++;
    s->offset = offset; s->size = 4; s->phase = 1;
    memcpy(s->before, &before, 4); memcpy(s->after, &after, 4);
}

// ---- Mach-O layout (thin arm64 executable, __TEXT at file offset 0) ----
static inline bool SAPJBParseImage(const uint8_t *base, size_t available, SAPJBImage *im) {
    memset(im, 0, sizeof(*im));
    if (available < 32) return false;
    uint32_t magic, cpu, ncmds, sizeofcmds;
    memcpy(&magic, base, 4); memcpy(&cpu, base + 4, 4); memcpy(&ncmds, base + 16, 4); memcpy(&sizeofcmds, base + 20, 4);
    if (magic != 0xfeedfacf || cpu != 0x100000c || ncmds > 1024 || sizeofcmds > 1048576 || 32 + (size_t)sizeofcmds > available) return false;
    size_t cursor = 32, end = 32 + sizeofcmds, first = SIZE_MAX;
    bool text = false;
    for (uint32_t i = 0; i < ncmds; i++) {
        uint32_t cmd, length;
        if (end - cursor < 8) return false;
        memcpy(&cmd, base + cursor, 4); memcpy(&length, base + cursor + 4, 4);
        if (length < 8 || length > end - cursor) return false;
        if (cmd == 0x19) {
            if (length < 72) return false;
            uint64_t vmaddr, vmsize, fileoff, filesize; uint32_t nsects;
            memcpy(&vmaddr, base + cursor + 24, 8); memcpy(&vmsize, base + cursor + 32, 8);
            memcpy(&fileoff, base + cursor + 40, 8); memcpy(&filesize, base + cursor + 48, 8);
            memcpy(&nsects, base + cursor + 64, 4);
            if (nsects > (length - 72) / 80) return false;
            bool isText = !strncmp((const char *)base + cursor + 8, "__TEXT", 16);
            if (isText) {
                if (fileoff != 0 || filesize > vmsize || filesize > available) return false;
                im->textSize = (size_t)filesize; im->tailStart = 0; text = true;
            }
            for (uint32_t j = 0; j < nsects; j++) {
                size_t section = cursor + 72 + (size_t)j * 80;
                uint64_t addr, size; uint32_t offset;
                memcpy(&addr, base + section + 32, 8); memcpy(&size, base + section + 40, 8); memcpy(&offset, base + section + 48, 4);
                if (offset && offset < first) first = offset;
                if (!isText || !offset) continue;
                if ((uint64_t)offset + size > filesize) return false;
                if (offset + size > im->tailStart) im->tailStart = (size_t)(offset + size);
                if (!strncmp((const char *)base + section, "__text", 16)) {
                    if (addr - vmaddr != offset) return false;
                    im->codeOffset = offset; im->codeSize = (size_t)size & ~(size_t)3;
                }
            }
        }
        cursor += length;
    }
    if (cursor != end || !text || !im->codeSize || first == SIZE_MAX) return false;
    im->base = base; im->commandsEnd = end; im->firstSection = first;
    return true;
}

// ---- Shared instruction decoding ----
static inline bool SAPJBBranchTo(uint32_t word, uint32_t opcode, size_t pc, size_t *target) {
    if ((word & 0xfc000000u) != opcode) return false;
    int64_t delta = (int64_t)(word & 0x3ffffffu);
    if (delta & 0x2000000) delta -= 0x4000000;
    *target = (size_t)((int64_t)pc + delta * 4);
    return true;
}
// patch_native_restrictions.reachable(): |delta| < 128 MiB.
static inline bool SAPJBInRange(size_t from, size_t to) {
    int64_t delta = (int64_t)to - (int64_t)from;
    return !(delta % 4) && delta > -(1LL << 27) && delta < (1LL << 27);
}
static inline uint32_t SAPJBBranch(uint32_t opcode, size_t from, size_t to) {
    return opcode | ((uint32_t)(((int64_t)to - (int64_t)from) / 4) & 0x3ffffffu);
}

// ---- Offline access default (patch_offline_access_default.py) ----
typedef struct { uint32_t imm, rn, rt; } SAPJBMem;
static inline bool SAPJBLoadStore(uint32_t word, uint32_t opcode, uint32_t scale, SAPJBMem *m) {
    if ((word & 0xffc00000u) != opcode) return false;
    m->imm = ((word >> 10) & 0xfffu) * scale; m->rn = (word >> 5) & 31; m->rt = word & 31;
    return true;
}
static inline bool SAPJBMovzW(uint32_t word, uint32_t value, uint32_t reg) {
    return (word & 0xffe00000u) == 0x52800000u && ((word >> 5) & 0xffffu) == value && (word & 31) == reg;
}
static inline bool SAPJBMatchAccess(const uint32_t *w, size_t n, size_t index, size_t base, uint32_t out[3][2]) {
    uint32_t orr = w[index], reg = orr & 31;
    if ((orr & 0xfffffc00u) != 0x32180000u || ((orr >> 5) & 31) != reg || index < 4 || index + 6 >= n) return false;
    SAPJBMem load, has, value3, a;
    if (!SAPJBLoadStore(w[index - 1], 0x39400000u, 1, &load) || load.rt != reg) return false;
    uint32_t def = load.imm, obj = load.rn;
    if (obj == reg) return false;
    size_t position = index + 1;
    int pointer = -1;
    if ((w[position] & 0xffc003e0u) == 0xf94003e0u) { pointer = (int)(w[position] & 31); position++; }
    uint32_t store = w[position];
    if ((store & 0xfffffc00u) != 0x79000000u || (store & 31) != reg || (pointer >= 0 && ((store >> 5) & 31) != (uint32_t)pointer)) return false;
    if (!SAPJBMovzW(w[position + 1], 1, reg)) return false;
    if (!SAPJBLoadStore(w[position + 2], 0x39000000u, 1, &has) || has.rn != obj || has.rt != reg) return false;
    int64_t value = (int64_t)has.imm - 2;
    size_t joined = position + 3;
    if (joined + 1 >= n || !SAPJBMovzW(w[joined], 2, reg)) return false;
    if (!SAPJBLoadStore(w[joined + 1], 0xb9000000u, 4, &value3) || (int64_t)value3.imm != value + 3 || value3.rn != obj || value3.rt != reg) return false;
    size_t target;
    if (!SAPJBBranchTo(w[index - 2], 0x14000000u, base + (index - 2) * 4, &target) || target != base + joined * 4) return false;
    if (!SAPJBLoadStore(w[index - 3], 0x39000000u, 1, &a) || (int64_t)a.imm != value || a.rn != obj || a.rt != reg) return false;
    if (!SAPJBLoadStore(w[index - 4], 0x39400000u, 1, &a) || a.imm != def || a.rn != obj || a.rt != reg) return false;
    out[0][0] = (uint32_t)(index - 4); out[0][1] = SAPJBBranch(0x14000000u, base + (index - 4) * 4, base + (index - 1) * 4);
    out[1][0] = (uint32_t)(index - 1); out[1][1] = 0x52800020u | reg;
    out[2][0] = (uint32_t)index;       out[2][1] = 0xd503201fu;
    return true;
}
static inline void SAPJBFindOfflineAccessDefault(const SAPJBImage *im, SAPJBShapeResult *r) {
    memset(r, 0, sizeof(*r));
    const uint32_t *w = (const uint32_t *)(im->base + im->codeOffset);
    size_t n = im->codeSize / 4, matches = 0;
    uint32_t found[3][2] = {{0}}, candidate[3][2];
    for (size_t i = 0; i < n; i++) {
        if ((w[i] & 0xfffffc00u) != 0x32180000u) continue;
        if (SAPJBMatchAccess(w, n, i, im->codeOffset, candidate)) { matches++; memcpy(found, candidate, sizeof(found)); }
    }
    if (matches != 1) {
        snprintf(r->reason, sizeof(r->reason), "the automatic Offline access default is missing or ambiguous (%zu)", matches);
        return;
    }
    for (int i = 0; i < 3; i++) SAPJBAddWord(r, im->codeOffset + (size_t)found[i][0] * 4, w[found[i][0]], found[i][1]);
    r->found = true;
}

// ---- Offline Backup default (patch_offline_backup_default.py) ----
static const char SAPJBBackupName[] = "\0core-offline\0offline_playable_cache"; // + its terminating NUL
static inline bool SAPJBAdrp(uint32_t word, size_t pc, uint32_t *reg, size_t *page) {
    if ((word & 0x9f000000u) != 0x90000000u) return false;
    int64_t imm = (int64_t)((((word >> 5) & 0x7ffffu) << 2) | ((word >> 29) & 3));
    if (imm & (1 << 20)) imm -= 1 << 21;
    *reg = word & 31; *page = (size_t)((int64_t)(pc & ~(size_t)0xfff) + imm * 4096);
    return true;
}
static inline void SAPJBFindOfflineBackupDefault(const SAPJBImage *im, SAPJBShapeResult *r) {
    memset(r, 0, sizeof(*r));
    const size_t nameSize = sizeof(SAPJBBackupName), nameOffset = sizeof("\0core-offline"); // 14, as NAME_OFFSET
    size_t position = SIZE_MAX, hits = 0;
    for (size_t at = 0; at + nameSize <= im->textSize; at++) {
        if (im->base[at] || im->base[at + 1] != 'c') continue;
        if (!memcmp(im->base + at, SAPJBBackupName, nameSize)) { if (!hits++) position = at; }
    }
    if (hits != 1) { snprintf(r->reason, sizeof(r->reason), "the flag's name is missing or not unique"); return; }
    size_t name = position + nameOffset;
    const uint32_t *w = (const uint32_t *)(im->base + im->codeOffset);
    size_t n = im->codeSize / 4, base = im->codeOffset, fragment = 0, fragments = 0;
    uint32_t add = 0x91000063u | (uint32_t)((name & 0xfff) << 10);
    for (size_t i = 0; i < n; i++) {
        if (w[i] != add) continue;
        bool paged = false;
        for (size_t back = 1; back < 4 && !paged; back++) {
            uint32_t reg; size_t page;
            paged = i >= back && SAPJBAdrp(w[i - back], base + (i - back) * 4, &reg, &page) && reg == 3 && page == (name & ~(size_t)0xfff);
        }
        if (!paged) continue;
        size_t start = i;
        while (start > 0 && i - start < 8 && w[start - 1] != 0xd65f03c0u) start--;
        if (start > 0 && w[start - 1] == 0xd65f03c0u) { fragments++; fragment = base + start * 4; }
    }
    if (fragments != 1) { snprintf(r->reason, sizeof(r->reason), "the flag's fragment is missing or ambiguous (%zu)", fragments); return; }
    size_t calls = 0;
    for (size_t i = 0; i + 1 < n; i++) {
        size_t target;
        if (!SAPJBBranchTo(w[i], 0x94000000u, base + i * 4, &target) || target != fragment) continue;
        calls++;
        size_t address = base + (i + 1) * 4, helper, next;
        if (!SAPJBBranchTo(w[i + 1], 0x94000000u, address, &helper) || helper < base || helper + 8 > base + n * 4 ||
            w[(helper - base) / 4] != 0x52800005u) {
            snprintf(r->reason, sizeof(r->reason), "a call site at 0x%zx has another shape", address); r->count = 0; return;
        }
        if (!SAPJBBranchTo(w[(helper - base) / 4 + 1], 0x14000000u, helper + 4, &next)) {
            snprintf(r->reason, sizeof(r->reason), "the default helper at 0x%zx has another shape", helper); r->count = 0; return;
        }
        // Any default-true twin of the helper does the same; the nearest one keeps the bl in range.
        size_t twin = 0; int64_t best = INT64_MAX;
        for (size_t j = 0; j + 1 < n; j++) {
            size_t to;
            if (w[j] != 0x52800025u || !SAPJBBranchTo(w[j + 1], 0x14000000u, base + (j + 1) * 4, &to) || to != next) continue;
            size_t candidate = base + j * 4;
            int64_t distance = (int64_t)candidate - (int64_t)address;
            if (distance < -(1LL << 27) || distance >= (1LL << 27)) continue;
            if (distance < 0) distance = -distance;
            if (distance < best) { best = distance; twin = candidate; }
        }
        if (best == INT64_MAX) {
            snprintf(r->reason, sizeof(r->reason), "no default-true twin for 0x%zx within branch range", next); r->count = 0; return;
        }
        if (r->count == SAPJBMaxSites) { snprintf(r->reason, sizeof(r->reason), "too many call sites"); r->count = 0; return; }
        SAPJBAddWord(r, address, w[i + 1], SAPJBBranch(0x94000000u, address, twin));
    }
    if (!calls) { snprintf(r->reason, sizeof(r->reason), "the flag's fragment is never called"); return; }
    r->found = true;
}

// ---- Key request mode (patch_key_request_mode.py) ----
static inline void SAPJBFindKeyRequestMode(const SAPJBImage *im, SAPJBShapeResult *r) {
    memset(r, 0, sizeof(*r));
    const uint32_t modeZero = 0x52800002u, modeOne = 0x52800022u;
    size_t matches = 0, site = 0;
    for (size_t s = 0; s < sizeof(SAPKeyRequestShapes) / sizeof(SAPKeyRequestShapes[0]); s++) {
        const SAPKeyRequestShape *shape = SAPKeyRequestShapes + s;
        uint8_t patched[256];
        bool variant = shape->size <= sizeof(patched) && shape->delta + 4 <= shape->size &&
                       SAPJBWord(shape->window, shape->delta) == modeOne;
        if (variant) { memcpy(patched, shape->window, shape->size); memcpy(patched + shape->delta, &modeZero, 4); }
        for (int form = 0; form < (variant ? 2 : 1); form++) {
            const uint8_t *window = form ? patched : shape->window;
            uint32_t head = SAPJBWord(window, 0);
            for (size_t at = 0; at + shape->size <= im->textSize; at += 4) {
                if (SAPJBWord(im->base, at) != head || memcmp(im->base + at, window, shape->size)) continue;
                matches++; site = at + shape->delta;
            }
        }
    }
    if (matches != 1) {
        snprintf(r->reason, sizeof(r->reason), "the key-request call-site shape is missing or ambiguous (%zu)", matches);
        return;
    }
    if (site % 4 || site + 4 > im->textSize) { snprintf(r->reason, sizeof(r->reason), "the key-request call site is outside executable text"); return; }
    uint32_t old = SAPJBWord(im->base, site);
    if (old == modeZero) { r->found = r->alreadyApplied = true; return; }
    if (old != modeOne) { snprintf(r->reason, sizeof(r->reason), "unexpected instruction at the key-request call site: 0x%08x", old); return; }
    SAPJBAddWord(r, site, modeOne, modeZero);
    r->found = true;
}

// ---- Restriction guard (patch_native_restrictions.py) ----
enum { SAPJBGuardBytes = (int)sizeof(SAPRestrictionGuardPrefix) + 4 };
static inline void SAPJBGuardStub(size_t cave, size_t setter, uint8_t out[SAPJBGuardBytes]) {
    memcpy(out, SAPRestrictionGuardPrefix, sizeof(SAPRestrictionGuardPrefix));
    uint32_t back = SAPJBBranch(0x14000000u, cave + sizeof(SAPRestrictionGuardPrefix), setter + 4);
    memcpy(out + sizeof(SAPRestrictionGuardPrefix), &back, 4);
}
static inline bool SAPJBZero(const uint8_t *bytes, size_t size) {
    for (size_t i = 0; i < size; i++) if (bytes[i]) return false;
    return true;
}
static inline void SAPJBFindRestrictionGuard(const SAPJBImage *im, SAPJBShapeResult *r) {
    memset(r, 0, sizeof(*r));
    size_t originals = 0, guarded = 0, setter = 0;
    for (size_t at = 0; at + 16 <= im->textSize; at += 4) {
        if (memcmp(im->base + at + 8, SAPRestrictionSetterTail, sizeof(SAPRestrictionSetterTail))) continue;
        if (!memcmp(im->base + at, SAPRestrictionSetterHead, sizeof(SAPRestrictionSetterHead))) { originals++; setter = at; continue; }
        size_t cave; uint8_t stub[SAPJBGuardBytes];
        if (!SAPJBBranchTo(SAPJBWord(im->base, at), 0x14000000u, at, &cave) || cave + SAPJBGuardBytes > im->textSize) continue;
        SAPJBGuardStub(cave, at, stub);
        if (!memcmp(im->base + cave, stub, sizeof(stub))) { guarded++; setter = at; }
    }
    if (originals + guarded != 1) {
        snprintf(r->reason, sizeof(r->reason), "restriction setter shape found %zu times unguarded and %zu guarded", originals, guarded);
        return;
    }
    if (guarded) { r->found = r->alreadyApplied = true; return; }
    const size_t size = SAPJBGuardBytes;
    size_t cave = SIZE_MAX;
    // The header padding from its end (load commands added later still fit), then the space after the last section.
    if (im->firstSection >= size + im->commandsEnd) {
        for (int64_t start = (int64_t)((im->firstSection - size) & ~(size_t)15); start >= (int64_t)im->commandsEnd && cave == SIZE_MAX; start -= 16) {
            if (!SAPJBInRange(setter, (size_t)start) || !SAPJBInRange(setter + 4, (size_t)start + size - 4)) break;
            if (SAPJBZero(im->base + start, size)) cave = (size_t)start;
        }
    }
    for (size_t start = (im->tailStart + 15) & ~(size_t)15; cave == SIZE_MAX && start + size <= im->textSize; start += 16) {
        if (!SAPJBInRange(setter, start) || !SAPJBInRange(setter + 4, start + size - 4)) break;
        if (SAPJBZero(im->base + start, size)) cave = start;
    }
    if (cave == SIZE_MAX) { snprintf(r->reason, sizeof(r->reason), "no reachable zero-filled __TEXT padding"); return; }
    SAPJBSite *payload = r->sites + r->count++;
    payload->offset = cave; payload->size = (uint32_t)size; payload->phase = 0;
    memset(payload->before, 0, size);
    SAPJBGuardStub(cave, setter, payload->after);
    uint32_t head; memcpy(&head, SAPRestrictionSetterHead, 4);
    SAPJBAddWord(r, setter, head, SAPJBBranch(0x14000000u, setter, cave));
    r->found = true;
}
