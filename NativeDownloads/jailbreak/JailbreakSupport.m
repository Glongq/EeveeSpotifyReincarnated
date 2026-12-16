// Jailbreak bootstrap: apply the generic Pixie patches to the loaded Spotify executable at launch.
//
// The IPA build (`build_eevee_9192.py --generic`) writes four patches into the executable, each located by
// code shape. A jailbreak package cannot change the executable on disk, so the companion finds the same
// sites in memory (CodeShapePatches.h, a line-for-line port of the Python finders) and writes them through
// the Substrate-compatible MSHookMemory before Spotify's own code runs. Each patch is its own transaction:
// every original byte is verified before the first write, each write is read back, and a failed patch is
// rolled back. An unknown shape skips that patch only, as in the generic IPA build: the runtime falls back to
// re-applying the download limits without the guard.
#import "JailbreakSupport.h"
#import "GuardedPatches.h"
#import "CodeShapePatches.h"
#import <dlfcn.h>
#import <mach/mach.h>
#import <mach-o/dyld.h>
#import <mach-o/loader.h>

static void (*hookMemory)(void *, const void *, size_t);
static BOOL bootstrapUsable;
static NSString *reason = @"not_started";
static NSMutableDictionary *details;
static NSMutableArray *writeFailures;

static bool readMemory(void *context, uintptr_t offset, void *out, size_t size) {
    uintptr_t base = (uintptr_t)context;
    if (offset > UINTPTR_MAX - base || size > UINTPTR_MAX - base - offset) return false;
    vm_size_t copied = 0;
    return vm_read_overwrite(mach_task_self(), base + offset, size, (vm_address_t)out, &copied) == KERN_SUCCESS && copied == size;
}
static bool writeMemory(void *context, uintptr_t offset, const void *bytes, size_t size) {
    hookMemory((void *)((uintptr_t)context + offset), bytes, size);
    uint8_t observed[SAPJBMaxBytes];
    BOOL readable = size <= sizeof(observed) && readMemory(context, offset, observed, size);
    BOOL matches = readable && !memcmp(bytes, observed, size);
    if (!matches && writeFailures.count < 16)
        [writeFailures addObject:@{@"offset":[NSString stringWithFormat:@"0x%lx", (unsigned long)offset], @"size":@(size), @"readable":@(readable)}];
    return matches; // MSHookMemory returns void: verify what it actually wrote.
}

// The audio import redirection belongs to targeted builds (trace and export); the generic patches do not
// use it. AudioProbe.c still declares the jailbreak rebinding entry point, so it reports "not rebound".
bool SAPJBRebindImport(const char *symbol, void *replacement, void **original) {
    (void)symbol; (void)replacement;
    if (original) *original = NULL;
    return false;
}

static NSString *hex(const uint8_t *bytes, size_t size) {
    NSMutableString *value = [NSMutableString stringWithCapacity:size * 2];
    for (size_t i = 0; i < size; i++) [value appendFormat:@"%02x", bytes[i]];
    return value;
}

// The unique main executable mapping (dyld image indices are not an identity).
static uintptr_t mainExecutable(NSMutableArray *candidates) {
    uintptr_t image = 0;
    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        uintptr_t base = (uintptr_t)_dyld_get_image_header(i);
        struct mach_header_64 header;
        if (!readMemory((void *)base, 0, &header, sizeof(header))) continue;
        if (header.magic != MH_MAGIC_64 || header.cputype != CPU_TYPE_ARM64 || header.filetype != MH_EXECUTE) continue;
        [candidates addObject:@{@"dyld_index":@(i), @"path":@(_dyld_get_image_name(i) ?: "unavailable")}];
        image = base;
    }
    return candidates.count == 1 ? image : 0;
}

static void *memoryBackend(void) {
    void *symbol = dlsym(RTLD_DEFAULT, "MSHookMemory");
    static const char *libraries[] = {"/var/jb/usr/lib/libellekit.dylib", "/var/jb/usr/lib/libsubstrate.dylib",
        "/usr/lib/libellekit.dylib", "/usr/lib/libsubstrate.dylib"};
    for (size_t i = 0; !symbol && i < sizeof(libraries) / sizeof(libraries[0]); i++) {
        void *handle = dlopen(libraries[i], RTLD_NOW);
        if (handle) symbol = dlsym(handle, "MSHookMemory");
    }
    return symbol;
}

static NSDictionary *applyShape(NSString *name, const SAPJBImage *image, void (*find)(const SAPJBImage *, SAPJBShapeResult *)) {
    SAPJBShapeResult result;
    CFAbsoluteTime started = CFAbsoluteTimeGetCurrent();
    find(image, &result);
    NSMutableDictionary *entry = [@{@"patch":name, @"search_ms":@((int)((CFAbsoluteTimeGetCurrent() - started) * 1000))} mutableCopy];
    if (!result.found) { entry[@"applied"] = @NO; entry[@"reason"] = @(result.reason); return entry; }
    if (result.alreadyApplied) { entry[@"applied"] = @YES; entry[@"already_applied"] = @YES; return entry; }
    NSMutableArray *sites = [NSMutableArray array];
    SAPJBPatch patches[SAPJBMaxSites];
    for (unsigned i = 0; i < result.count; i++) {
        const SAPJBSite *site = result.sites + i;
        patches[i] = (SAPJBPatch){site->offset, site->size, site->before, site->after, site->phase};
        [sites addObject:@{@"offset":[NSString stringWithFormat:@"0x%zx", site->offset],
                           @"old":hex(site->before, MIN(site->size, 16)), @"new":hex(site->after, MIN(site->size, 16))}];
    }
    entry[@"sites"] = sites;
    if (!hookMemory) { entry[@"applied"] = @NO; entry[@"reason"] = @"memory_patch_backend_unavailable"; return entry; }
    SAPJBResult applied = SAPJBApply((void *)image->base, readMemory, writeMemory, patches, result.count);
    NSString *states[] = {@"installed", @"already_installed", @"native_bytes_differ", @"patch_write_failed", @"patch_rollback_failed"};
    entry[@"result"] = states[applied];
    entry[@"applied"] = @(applied == SAPJBInstalled || applied == SAPJBAlreadyInstalled);
    if (applied == SAPJBRollbackFailed) bootstrapUsable = NO;
    return entry;
}

bool SAPInstallJailbreakSupport(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        details = [@{@"bootstrap_revision":@"code-shape-1"} mutableCopy];
        writeFailures = [NSMutableArray array];
        NSString *identifier = NSBundle.mainBundle.bundleIdentifier;
        details[@"bundle_identifier"] = identifier ?: @"unavailable";
        details[@"spotify_version"] = NSBundle.mainBundle.infoDictionary[@"CFBundleShortVersionString"] ?: @"unavailable";
        if (![identifier isEqual:@"com.spotify.client"]) { reason = @"bundle_identifier_mismatch"; return; }
        NSMutableArray *candidates = [NSMutableArray array];
        uintptr_t base = mainExecutable(candidates);
        details[@"executable_candidates"] = candidates;
        if (!base) { reason = candidates.count ? @"multiple_executable_images" : @"executable_unavailable"; return; }
        SAPJBImage image;
        // The executable is mapped and its __TEXT is readable; the parser bounds itself by the load commands.
        if (!SAPJBParseImage((const uint8_t *)base, SIZE_MAX, &image)) { reason = @"executable_layout_unsupported"; return; }
        details[@"text_bytes"] = @(image.textSize);
        hookMemory = memoryBackend();
        Dl_info backend = {0};
        if (hookMemory && dladdr((void *)hookMemory, &backend) && backend.dli_fname) details[@"memory_patch_backend_image"] = @(backend.dli_fname);
        // Past this point Pixie runs whatever the patches do: a missing shape only skips that patch.
        bootstrapUsable = YES;
        CFAbsoluteTime started = CFAbsoluteTimeGetCurrent();
        // The order of the generic IPA build; the guard comes last and takes padding nothing else claimed.
        NSArray *patches = @[applyShape(@"offline_access_default", &image, SAPJBFindOfflineAccessDefault),
                             applyShape(@"offline_backup_default", &image, SAPJBFindOfflineBackupDefault),
                             applyShape(@"key_request_mode", &image, SAPJBFindKeyRequestMode),
                             applyShape(@"restriction_guard", &image, SAPJBFindRestrictionGuard)];
        details[@"patches"] = patches;
        details[@"total_ms"] = @((int)((CFAbsoluteTimeGetCurrent() - started) * 1000));
        details[@"write_verification_failures"] = writeFailures;
        reason = !hookMemory ? @"memory_patch_backend_unavailable" : bootstrapUsable ? @"complete" : @"patch_rollback_failed";
        NSMutableArray *summary = [NSMutableArray array];
        for (NSDictionary *patch in patches) [summary addObject:[NSString stringWithFormat:@"%@=%@", patch[@"patch"], [patch[@"applied"] boolValue] ? @"yes" : (patch[@"reason"] ?: patch[@"result"])]];
        NSLog(@"[Pixie] jailbreak patches (%@ ms): %@", details[@"total_ms"], [summary componentsJoinedByString:@", "]);
    });
    return bootstrapUsable;
}

NSDictionary *SAPJailbreakSupportReport(void) {
    NSMutableDictionary *report = [details mutableCopy] ?: [NSMutableDictionary dictionary];
    // Read by the native offline adapter: Pixie may run unless a failed patch could not be rolled back.
    report[@"native_patches_ready"] = @(bootstrapUsable);
    report[@"reason"] = reason;
    return report;
}
