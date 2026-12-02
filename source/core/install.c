// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
// ImportTicket (es, command 1) and PushApplicationRecord (ns's application
// manager, command 16), which libnx does not wrap, are called as Awoo and
// CyberFoil call them (Adubbz's Tinfoil, MIT).
#include "core/install.h"

#include <stdlib.h>
#include <string.h>
#include <switch.h>

#include "bl_trace.h"

static bool               s_open;
static NcmContentStorage  s_storage;
static NcmContentMetaDatabase s_meta;
static NcmStorageId       s_storage_id;

// ns's NsApplicationRecordType (3: installed), which libnx does not name.
#define CORE_RECORD_INSTALLED 3
static Service            s_es;
static Service            s_ns_app;
static bool               s_ns_app_owned;

// The sources the keys are derived from (public, the same on every console).
static const u8 HEADER_KEK_SOURCE[16] = {0x1F, 0x12, 0x91, 0x3A, 0x4A, 0xCB, 0xF0, 0x0D,
                                         0x4C, 0xDE, 0x3A, 0xF6, 0xD5, 0x23, 0x88, 0x2A};
static const u8 HEADER_KEY_SOURCE[32] = {0x5A, 0x3E, 0xD8, 0x4F, 0xDE, 0xC0, 0xD8, 0x26, 0x31, 0xF7, 0xE2,
                                         0x5D, 0x19, 0x7B, 0xF5, 0xD0, 0x1C, 0x9B, 0x7B, 0xFA, 0xF6, 0x28,
                                         0x18, 0x3D, 0x71, 0xF6, 0x4D, 0x73, 0xF1, 0x50, 0xB9, 0xD2};
static const u8 KEY_AREA_KEY_SOURCE[3][16] = {
    {0x7F, 0x59, 0x97, 0x1E, 0x62, 0x9F, 0x36, 0xA1, 0x30, 0x98, 0x06, 0x6F, 0x21, 0x44, 0xC3, 0x0D},   // application
    {0x32, 0x7D, 0x36, 0x08, 0x5A, 0xD1, 0x75, 0x8D, 0xAB, 0x4E, 0x6F, 0xBA, 0xA5, 0x55, 0xD8, 0x82},   // ocean
    {0x87, 0x45, 0xF1, 0xBB, 0xA6, 0xBE, 0x79, 0x64, 0x7D, 0x04, 0x8B, 0xA6, 0x7B, 0x5F, 0xDA, 0x4A},   // system
};

static NcmContentId as_content(const u8 id[16])
{
    NcmContentId c;
    memcpy(c.c, id, 16);
    return c;
}

static NcmPlaceHolderId as_placeholder(const u8 id[16])
{
    NcmPlaceHolderId p;
    memcpy(p.uuid.uuid, id, 16);
    return p;
}

static NcmContentMetaKey as_key(const CoreMetaKey *k)
{
    NcmContentMetaKey m;
    memset(&m, 0, sizeof m);
    m.id = k->id;
    m.version = k->version;
    m.type = k->type;
    m.install_type = k->install_type;
    return m;
}

Result core_install_open(CoreStorage storage)
{
    if (s_open && s_storage_id == (NcmStorageId)storage) {
        BL_TRACE(BL_LOG_VERBOSE, "core", "install services already open on storage %d", (int)storage);
        return 0;
    }
    core_install_close();
    BL_TRACE(BL_LOG_DEBUG, "core", "opening install services on storage %d", (int)storage);
    Result rc = ncmInitialize();
    BL_TRACE(BL_LOG_DEBUG, "core", "ncm init rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "ncm unavailable: 0x%08X", (unsigned)rc);
        return rc;
    }
    rc = ncmOpenContentStorage(&s_storage, (NcmStorageId)storage);
    if (R_SUCCEEDED(rc)) {
        rc = ncmOpenContentMetaDatabase(&s_meta, (NcmStorageId)storage);
        BL_TRACE(BL_LOG_DEBUG, "core", "ncm meta database open rc=0x%08X", (unsigned)rc);
        if (R_FAILED(rc)) ncmContentStorageClose(&s_storage);
    }
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "ncm storage open failed: 0x%08X", (unsigned)rc);
        ncmExit();
        return rc;
    }
    rc = smGetService(&s_es, "es");
    BL_TRACE(BL_LOG_DEBUG, "core", "es service rc=0x%08X", (unsigned)rc);
    if (R_SUCCEEDED(rc)) rc = nsInitialize();
    if (R_SUCCEEDED(rc)) {
        if (hosversionBefore(3, 0, 0)) {
            s_ns_app = *nsGetServiceSession_ApplicationManagerInterface();
            s_ns_app_owned = false;
        } else {
            rc = nsGetApplicationManagerInterface(&s_ns_app);
            s_ns_app_owned = R_SUCCEEDED(rc);
        }
    }
    if (R_SUCCEEDED(rc)) rc = splCryptoInitialize();
    BL_TRACE(BL_LOG_DEBUG, "core", "ns/spl setup rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "install services open failed: 0x%08X", (unsigned)rc);
        ncmContentMetaDatabaseClose(&s_meta);
        ncmContentStorageClose(&s_storage);
        ncmExit();
        if (serviceIsActive(&s_es)) serviceClose(&s_es);
        if (s_ns_app_owned) serviceClose(&s_ns_app);
        nsExit();
        return rc;
    }
    s_storage_id = (NcmStorageId)storage;
    s_open = true;
    BL_TRACE(BL_LOG_INFO, "core", "install services open on storage %d", (int)storage);
    return 0;
}

void core_install_close(void)
{
    if (!s_open) {
        BL_TRACE(BL_LOG_VERBOSE, "core", "install services not open, nothing to close");
        return;
    }
    ncmContentMetaDatabaseClose(&s_meta);
    ncmContentStorageClose(&s_storage);
    ncmExit();
    serviceClose(&s_es);
    if (s_ns_app_owned) serviceClose(&s_ns_app);
    nsExit();
    splCryptoExit();
    s_open = false;
    BL_TRACE(BL_LOG_DEBUG, "core", "install services closed");
}

Result core_content_has(const u8 id[16], bool *out)
{
    const NcmContentId c = as_content(id);
    return ncmContentStorageHas(&s_storage, out, &c);
}

Result core_placeholder_create(const u8 id[16], u64 size)
{
    const NcmContentId     c = as_content(id);
    const NcmPlaceHolderId p = as_placeholder(id);
    const Result rc = ncmContentStorageCreatePlaceHolder(&s_storage, &c, &p, (s64)size);
    BL_TRACE(BL_LOG_DEBUG, "core", "placeholder create %02X%02X.. size=%llu rc=0x%08X", id[0], id[1],
             (unsigned long long)size, (unsigned)rc);
    return rc;
}

Result core_placeholder_write(const u8 id[16], u64 offset, const void *data, size_t size)
{
    const NcmPlaceHolderId p = as_placeholder(id);
    return ncmContentStorageWritePlaceHolder(&s_storage, &p, offset, data, size);
}

Result core_placeholder_flush(void)
{
    const Result rc = ncmContentStorageFlushPlaceHolder(&s_storage);
    BL_TRACE(BL_LOG_VERBOSE, "core", "placeholder flush rc=0x%08X", (unsigned)rc);
    return rc;
}

Result core_placeholder_register(const u8 id[16])
{
    const NcmContentId     c = as_content(id);
    const NcmPlaceHolderId p = as_placeholder(id);
    const Result           rc = ncmContentStorageRegister(&s_storage, &c, &p);
    BL_TRACE(BL_LOG_DEBUG, "core", "placeholder register %02X%02X.. rc=0x%08X", id[0], id[1], (unsigned)rc);
    return rc;
}

Result core_placeholder_register_as(const u8 placeholder[16], const u8 content[16])
{
    const NcmContentId     c = as_content(content);
    const NcmPlaceHolderId p = as_placeholder(placeholder);
    const Result           rc = ncmContentStorageRegister(&s_storage, &c, &p);
    BL_TRACE(BL_LOG_DEBUG, "core", "placeholder %02X%02X.. registered as %02X%02X.. rc=0x%08X", placeholder[0],
             placeholder[1], content[0], content[1], (unsigned)rc);
    return rc;
}

Result core_content_size(const u8 id[16], u64 *out)
{
    const NcmContentId c = as_content(id);
    s64                size = 0;
    const Result       rc = ncmContentStorageGetSizeFromContentId(&s_storage, &size, &c);
    if (R_SUCCEEDED(rc)) *out = (u64)size;
    return rc;
}

Result core_content_read(const u8 id[16], u64 offset, void *buf, size_t size)
{
    const NcmContentId c = as_content(id);
    return ncmContentStorageReadContentIdFile(&s_storage, buf, size, &c, (s64)offset);
}

void core_placeholder_delete(const u8 id[16])
{
    const NcmPlaceHolderId p = as_placeholder(id);
    const Result rc = ncmContentStorageDeletePlaceHolder(&s_storage, &p);
    BL_TRACE(BL_LOG_DEBUG, "core", "placeholder delete %02X%02X.. rc=0x%08X", id[0], id[1], (unsigned)rc);
}

Result core_placeholder_has(const u8 id[16], bool *out)
{
    const NcmPlaceHolderId p = as_placeholder(id);
    return ncmContentStorageHasPlaceHolder(&s_storage, out, &p);
}

Result core_placeholder_list(u8 (*out)[16], int max, int *count)
{
    *count = 0;
    if (max <= 0) return 0;
    NcmPlaceHolderId *ids = (NcmPlaceHolderId *)calloc((size_t)max, sizeof(NcmPlaceHolderId));
    if (!ids) return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    s32          n = 0;
    const Result rc = ncmContentStorageListPlaceHolder(&s_storage, ids, (s32)max, &n);
    if (R_SUCCEEDED(rc))
        for (s32 i = 0; i < n && i < max; i++) memcpy(out[i], ids[i].uuid.uuid, 16);
    if (R_SUCCEEDED(rc)) *count = n < max ? n : max;
    free(ids);
    BL_TRACE(BL_LOG_DEBUG, "core", "placeholder list rc=0x%08X found=%d (max %d)", (unsigned)rc, (int)n, max);
    return rc;
}

void core_content_delete(const u8 id[16])
{
    const NcmContentId c = as_content(id);
    bool               has = false;
    const Result rh = ncmContentStorageHas(&s_storage, &has, &c);
    if (R_SUCCEEDED(rh) && has) {
        const Result rd = ncmContentStorageDelete(&s_storage, &c);
        BL_TRACE(BL_LOG_DEBUG, "core", "content delete %02X%02X.. rc=0x%08X", id[0], id[1], (unsigned)rd);
    } else {
        BL_TRACE(BL_LOG_VERBOSE, "core", "content delete %02X%02X.. skipped: has rc=0x%08X has=%d", id[0], id[1],
                 (unsigned)rh, (int)has);
    }
}

Result core_free_space(u64 *out)
{
    s64          free_bytes = 0;
    const Result rc = ncmContentStorageGetFreeSpaceSize(&s_storage, &free_bytes);
    *out = R_SUCCEEDED(rc) && free_bytes > 0 ? (u64)free_bytes : 0;
    BL_TRACE(BL_LOG_DEBUG, "core", "storage free space %llu bytes rc=0x%08X", (unsigned long long)*out,
             (unsigned)rc);
    return rc;
}

Result core_meta_get(const CoreMetaKey *key, void *buf, u64 buf_size, u64 *size, bool *found)
{
    const NcmContentMetaKey k = as_key(key);
    bool                    has = false;
    Result                  rc = ncmContentMetaDatabaseHas(&s_meta, &has, &k);
    *found = false;
    *size = 0;
    if (R_FAILED(rc) || !has) {
        BL_TRACE(BL_LOG_DEBUG, "core", "meta %016llX v%u: has rc=0x%08X has=%d", (unsigned long long)key->id,
                 (unsigned)key->version, (unsigned)rc, (int)has);
        return rc;
    }
    rc = ncmContentMetaDatabaseGetSize(&s_meta, size, &k);
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "meta %016llX size query failed: 0x%08X", (unsigned long long)key->id,
                 (unsigned)rc);
        return rc;
    }
    *found = true;
    if (!buf) {
        BL_TRACE(BL_LOG_DEBUG, "core", "meta %016llX v%u found, %llu bytes", (unsigned long long)key->id,
                 (unsigned)key->version, (unsigned long long)*size);
        return 0;
    }
    u64 got = 0;
    rc = ncmContentMetaDatabaseGet(&s_meta, &k, &got, buf, buf_size < *size ? buf_size : *size);
    BL_TRACE(BL_LOG_DEBUG, "core", "meta %016llX v%u read %llu of %llu bytes rc=0x%08X",
             (unsigned long long)key->id, (unsigned)key->version, (unsigned long long)got,
             (unsigned long long)*size, (unsigned)rc);
    return rc;
}

Result core_meta_set(const CoreMetaKey *key, const void *record, u64 size)
{
    const NcmContentMetaKey k = as_key(key);
    const Result rc = ncmContentMetaDatabaseSet(&s_meta, &k, record, size);
    BL_TRACE(BL_LOG_DEBUG, "core", "meta set %016llX v%u (%llu bytes) rc=0x%08X", (unsigned long long)key->id,
             (unsigned)key->version, (unsigned long long)size, (unsigned)rc);
    return rc;
}

Result core_meta_remove(const CoreMetaKey *key)
{
    const NcmContentMetaKey k = as_key(key);
    const Result rc = ncmContentMetaDatabaseRemove(&s_meta, &k);
    BL_TRACE(BL_LOG_DEBUG, "core", "meta remove %016llX v%u rc=0x%08X", (unsigned long long)key->id,
             (unsigned)key->version, (unsigned)rc);
    return rc;
}

Result core_meta_commit(void)
{
    const Result rc = ncmContentMetaDatabaseCommit(&s_meta);
    BL_TRACE(BL_LOG_DEBUG, "core", "meta commit rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) BL_TRACE(BL_LOG_WARN, "core", "meta commit failed: 0x%08X", (unsigned)rc);
    return rc;
}

Result core_push_application_record(u64 application_id, const CoreMetaKey *key)
{
    // ContentStorageRecord: the meta key, then the storage id (u64).
    struct {
        NcmContentMetaKey key;
        u64               storage_id;
    } record;
    record.key = as_key(key);
    record.storage_id = s_storage_id;
    const struct {
        u8  last_modified_event;
        u64 application_id;
    } in = {CORE_RECORD_INSTALLED, application_id};
    const Result rc = serviceDispatchIn(&s_ns_app, 16, in,
                                        .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                                        .buffers = {{&record, sizeof record}});
    BL_TRACE(BL_LOG_DEBUG, "core", "push application record %016llX rc=0x%08X", (unsigned long long)application_id,
             (unsigned)rc);
    return rc;
}

Result core_replace_application_record(u64 application_id, const CoreMetaKey *keys, size_t count)
{
    enum { MAX_KEYS = 8 };
    if (count == 0 || count > MAX_KEYS) {
        BL_TRACE(BL_LOG_WARN, "core", "replace record %016llX: bad key count %u", (unsigned long long)application_id,
                 (unsigned)count);
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
    struct {
        NcmContentMetaKey key;
        u64               storage_id;
    } records[MAX_KEYS];
    for (size_t i = 0; i < count; i++) {
        records[i].key = as_key(&keys[i]);
        records[i].storage_id = s_storage_id;
    }
    // IApplicationManagerInterface 27: DeleteApplicationRecord(u64 application_id).
    Result rc = serviceDispatchIn(&s_ns_app, 27, application_id);
    BL_TRACE(BL_LOG_DEBUG, "core", "delete application record %016llX rc=0x%08X", (unsigned long long)application_id,
             (unsigned)rc);
    if (R_FAILED(rc)) return rc;
    const struct {
        u8  last_modified_event;
        u64 application_id;
    } in = {CORE_RECORD_INSTALLED, application_id};
    rc = serviceDispatchIn(&s_ns_app, 16, in, .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
                           .buffers = {{records, count * sizeof records[0]}});
    BL_TRACE(BL_LOG_DEBUG, "core", "replace application record %016llX with %u keys rc=0x%08X",
             (unsigned long long)application_id, (unsigned)count, (unsigned)rc);
    return rc;
}

Result core_application_changed(u64 application_id, u32 launch_version)
{
    // IApplicationManagerInterface 404: InvalidateApplicationControlCache(u64 application_id).
    const Result rcc = serviceDispatchIn(&s_ns_app, 404, application_id);
    BL_TRACE(BL_LOG_DEBUG, "core", "control cache invalidate %016llX rc=0x%08X", (unsigned long long)application_id,
             (unsigned)rcc);
    if (launch_version == 0) return 0;
    Result rc = avmInitialize();
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "avm unavailable: 0x%08X", (unsigned)rc);
        return rc;
    }
    rc = avmPushLaunchVersion(application_id, launch_version);
    avmExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "launch version %u pushed for %016llX rc=0x%08X", (unsigned)launch_version,
             (unsigned long long)application_id, (unsigned)rc);
    return rc;
}

Result core_romfs_read_all(u64 application_id, CoreReadProgress progress, void *user, bool *opened)
{
    *opened = false;
    FsStorage storage;
    const Result ro = fsOpenDataStorageByProgramId(&storage, application_id);
    if (R_FAILED(ro)) {
        BL_TRACE(BL_LOG_DEBUG, "core", "romfs of %016llX not readable: 0x%08X", (unsigned long long)application_id,
                 (unsigned)ro);
        return 0;
    }
    *opened = true;
    s64    size = 0;
    Result rc = fsStorageGetSize(&storage, &size);
    enum { PIECE = 4 << 20 };
    void *buffer = R_SUCCEEDED(rc) ? malloc(PIECE) : NULL;
    if (R_SUCCEEDED(rc) && !buffer) rc = MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
    BL_TRACE(BL_LOG_DEBUG, "core", "romfs of %016llX: %lld bytes, rc=0x%08X", (unsigned long long)application_id,
             (long long)size, (unsigned)rc);
    for (s64 at = 0; R_SUCCEEDED(rc) && at < size; at += PIECE) {
        const s64 n = size - at < PIECE ? size - at : PIECE;
        rc = fsStorageRead(&storage, at, buffer, (u64)n);
        if (R_SUCCEEDED(rc) && progress && !progress(user, (u64)(at + n), (u64)size)) rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
    free(buffer);
    fsStorageClose(&storage);
    BL_TRACE(BL_LOG_DEBUG, "core", "romfs read of %016llX finished rc=0x%08X", (unsigned long long)application_id,
             (unsigned)rc);
    return rc;
}

Result core_import_ticket(const void *ticket, size_t ticket_size, const void *cert, size_t cert_size)
{
    const Result rc = serviceDispatch(
        &s_es, 1,
        .buffer_attrs = {SfBufferAttr_HipcMapAlias | SfBufferAttr_In, SfBufferAttr_HipcMapAlias | SfBufferAttr_In},
        .buffers = {{ticket, ticket_size}, {cert, cert_size}});
    BL_TRACE(BL_LOG_DEBUG, "core", "ticket import (%u bytes, cert %u) rc=0x%08X", (unsigned)ticket_size,
             (unsigned)cert_size, (unsigned)rc);
    return rc;
}

Result core_header_key(u8 out[32])
{
    u8     kek[16];
    Result rc = splCryptoGenerateAesKek(HEADER_KEK_SOURCE, 0, 0, kek);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, HEADER_KEY_SOURCE, out);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, HEADER_KEY_SOURCE + 16, out + 16);
    BL_TRACE(BL_LOG_DEBUG, "core", "header key derivation rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) BL_TRACE(BL_LOG_WARN, "core", "header key derivation failed: 0x%08X", (unsigned)rc);
    return rc;
}

Result core_unwrap_key(u8 generation, u8 index, const u8 in[16], u8 out[16])
{
    if (index > 2) {
        BL_TRACE(BL_LOG_WARN, "core", "key unwrap: bad key area index %u", (unsigned)index);
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
    u8     kek[16];
    Result rc = splCryptoGenerateAesKek(KEY_AREA_KEY_SOURCE[index], generation, 0, kek);
    if (R_SUCCEEDED(rc)) rc = splCryptoGenerateAesKey(kek, in, out);
    BL_TRACE(BL_LOG_DEBUG, "core", "key area key unwrap gen=%u index=%u rc=0x%08X", (unsigned)generation,
             (unsigned)index, (unsigned)rc);
    return rc;
}

_Static_assert(sizeof(CoreMetaKey) == sizeof(NcmContentMetaKey), "CoreMetaKey is NcmContentMetaKey's layout");

Result core_installed_list(CoreMetaKey *out, int max, int *count)
{
    *count = 0;
    const Result rc = ncmInitialize();
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "ncm unavailable for installed list: 0x%08X", (unsigned)rc);
        return rc;
    }
    const NcmStorageId storages[2] = {NcmStorageId_SdCard, NcmStorageId_BuiltInUser};
    for (int i = 0; i < 2 && *count < max; i++) {
        NcmContentMetaDatabase db;
        const Result ro = ncmOpenContentMetaDatabase(&db, storages[i]);
        if (R_FAILED(ro)) {
            BL_TRACE(BL_LOG_DEBUG, "core", "installed list: storage %d unavailable: 0x%08X", (int)storages[i],
                     (unsigned)ro);
            continue;
        }
        s32 total = 0, written = 0;
        const Result rl = ncmContentMetaDatabaseList(&db, &total, &written, (NcmContentMetaKey *)(out + *count),
                                                     (s32)(max - *count), NcmContentMetaType_Unknown, 0, 0, UINT64_MAX,
                                                     NcmContentInstallType_Full);
        BL_TRACE(BL_LOG_DEBUG, "core", "installed list: storage %d rc=0x%08X total=%d written=%d", (int)storages[i],
                 (unsigned)rl, (int)total, (int)written);
        if (R_SUCCEEDED(rl)) *count += written;
        ncmContentMetaDatabaseClose(&db);
    }
    ncmExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "installed list: %d entries", *count);
    return 0;
}

u32 core_system_version(void)
{
    return hosversionGet();
}
