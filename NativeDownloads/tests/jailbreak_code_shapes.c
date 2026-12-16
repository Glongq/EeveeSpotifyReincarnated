// Host harness for jailbreak/CodeShapePatches.h: find and apply the four generic patches to a Spotify
// executable file in the order the jailbreak bootstrap uses, write the result and print one line per patch.
// tools/test_jailbreak_shapes.py compares the output with the Python IPA patchers.
#include <stdio.h>
#include <stdlib.h>
#include "CodeShapePatches.h"

typedef void (*Finder)(const SAPJBImage *, SAPJBShapeResult *);

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s <Spotify executable> <output>\n", argv[0]); return 2; }
    FILE *in = fopen(argv[1], "rb");
    if (!in) { perror(argv[1]); return 2; }
    fseek(in, 0, SEEK_END); long length = ftell(in); fseek(in, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, in) != (size_t)length) { fprintf(stderr, "read failed\n"); return 2; }
    fclose(in);
    SAPJBImage image;
    if (!SAPJBParseImage(data, (size_t)length, &image)) { fprintf(stderr, "unsupported layout\n"); return 2; }
    const char *names[] = {"offline_access_default", "offline_backup_default", "key_request_mode", "restriction_guard"};
    Finder finders[] = {SAPJBFindOfflineAccessDefault, SAPJBFindOfflineBackupDefault, SAPJBFindKeyRequestMode, SAPJBFindRestrictionGuard};
    for (int i = 0; i < 4; i++) {
        SAPJBShapeResult r;
        finders[i](&image, &r);
        printf("%s applied=%d already=%d sites=%u", names[i], r.found, r.alreadyApplied, r.count);
        for (unsigned j = 0; j < r.count; j++) {
            const SAPJBSite *s = r.sites + j;
            if (memcmp(data + s->offset, s->before, s->size)) { printf(" BEFORE-MISMATCH@0x%zx\n", s->offset); return 1; }
            memcpy(data + s->offset, s->after, s->size);
            printf(" 0x%zx", s->offset);
        }
        if (!r.found) printf(" reason=\"%s\"", r.reason);
        printf("\n");
    }
    FILE *out = fopen(argv[2], "wb");
    if (!out || fwrite(data, 1, (size_t)length, out) != (size_t)length) { perror(argv[2]); return 2; }
    fclose(out);
    return 0;
}
