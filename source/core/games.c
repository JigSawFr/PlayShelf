// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/games.h"

#include <stdlib.h>
#include <string.h>
#include <switch.h>

#include "bl_trace.h"
#include "core/nacp.h"

// NacpStruct's display_version: 0x10 bytes at 0x3060.
#define NACP_DISPLAY_VERSION      0x3060
#define NACP_DISPLAY_VERSION_SIZE 0x10

// The console's language and its title entry in a control.nacp: read once.
static u8   s_language;
static u32  s_title_index;
static bool s_language_read;

static void read_language(void)
{
    if (s_language_read) return;
    s_language = nacp_console_language(&s_title_index);
    s_language_read = true;
    BL_TRACE(BL_LOG_DEBUG, "core", "console language %u, title index %u", (unsigned)s_language,
             (unsigned)s_title_index);
}

u8 core_game_language(void)
{
    read_language();
    return s_language;
}

bool core_game_control(u64 app_id, char *name, size_t name_size, char *version, size_t version_size, void *icon,
                       size_t *icon_size)
{
    if (name_size) name[0] = 0;
    if (version_size) version[0] = 0;
    *icon_size = 0;
    const Result rn = nsInitialize();
    if (R_FAILED(rn)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for control %016llX: 0x%08X", (unsigned long long)app_id,
                 (unsigned)rn);
        return false;
    }
    BL_TRACE(BL_LOG_VERBOSE, "core", "ns opened, reading control %016llX", (unsigned long long)app_id);
    NsApplicationControlData *cd = (NsApplicationControlData *)malloc(sizeof(*cd));
    u64  size = 0;
    bool ok = cd && nacp_read_control(app_id, cd, false, &size);
    if (!cd) BL_TRACE(BL_LOG_WARN, "core", "control buffer allocation failed");
    else if (!ok) BL_TRACE(BL_LOG_DEBUG, "core", "control %016llX unreadable", (unsigned long long)app_id);
    if (ok) {
        read_language();
        nacp_name(&cd->nacp, sizeof(cd->nacp), s_title_index, name, name_size);
        char shown[NACP_DISPLAY_VERSION_SIZE + 1] = {0};
        memcpy(shown, (const u8 *)&cd->nacp + NACP_DISPLAY_VERSION, NACP_DISPLAY_VERSION_SIZE);
        if (nacp_utf8_valid(shown, strlen(shown))) nacp_copy_utf8(version, version_size, shown);
        if (size > sizeof(cd->nacp)) {
            *icon_size = (size_t)(size - sizeof(cd->nacp));
            if (*icon_size > CORE_GAME_ICON_MAX) *icon_size = CORE_GAME_ICON_MAX;
            memcpy(icon, cd->icon, *icon_size);
        }
    }
    BL_TRACE(BL_LOG_VERBOSE, "core", "control %016llX: ok=%d size=%llu icon=%llu name=%d", (unsigned long long)app_id,
             (int)ok, (unsigned long long)size, (unsigned long long)*icon_size, (int)(name_size && name[0]));
    free(cd);
    nsExit();
    BL_TRACE(BL_LOG_VERBOSE, "core", "ns closed");
    return ok;
}

Result core_game_delete(u64 app_id)
{
    BL_TRACE(BL_LOG_INFO, "core", "deleting game %016llX", (unsigned long long)app_id);
    Result rc = nsInitialize();
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for delete: 0x%08X", (unsigned)rc);
        return rc;
    }
    rc = nsDeleteApplicationCompletely(app_id);
    nsExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "delete %016llX rc=0x%08X", (unsigned long long)app_id, (unsigned)rc);
    if (R_FAILED(rc))
        BL_TRACE(BL_LOG_WARN, "core", "game %016llX delete failed: 0x%08X", (unsigned long long)app_id, (unsigned)rc);
    return rc;
}

bool core_game_size(u64 app_id, u64 *bytes)
{
    *bytes = 0;
    const Result rn = nsInitialize();
    if (R_FAILED(rn)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for size: 0x%08X", (unsigned)rn);
        return false;
    }
    NsApplicationOccupiedSize size;
    const Result rc = nsCalculateApplicationOccupiedSize(app_id, &size);
    nsExit();
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_DEBUG, "core", "occupied size %016llX failed: 0x%08X", (unsigned long long)app_id,
                 (unsigned)rc);
        return false;
    }
    // Four entries of 0x20 bytes, one per storage: its id (a byte), then the
    // base game's, the update's and the add-ons' sizes (u64 each, at 8).
    for (int i = 0; i < 4; i++) {
        u64 parts[3];
        memcpy(parts, size.unk_x0 + i * 0x20 + 8, sizeof(parts));
        *bytes += parts[0] + parts[1] + parts[2];
        BL_TRACE(BL_LOG_VERBOSE, "core", "size %016llX storage %d: base=%llu update=%llu dlc=%llu",
                 (unsigned long long)app_id, i, (unsigned long long)parts[0], (unsigned long long)parts[1],
                 (unsigned long long)parts[2]);
    }
    BL_TRACE(BL_LOG_DEBUG, "core", "size %016llX total %llu bytes", (unsigned long long)app_id,
             (unsigned long long)*bytes);
    return true;
}

bool core_sd_space(u64 *total, u64 *free_bytes)
{
    *total = *free_bytes = 0;
    const Result rn = nsInitialize();
    if (R_FAILED(rn)) {
        BL_TRACE(BL_LOG_WARN, "core", "ns open failed for SD space: 0x%08X", (unsigned)rn);
        return false;
    }
    s64 all = 0, left = 0;
    const bool ok = R_SUCCEEDED(nsGetTotalSpaceSize(NcmStorageId_SdCard, &all)) &&
                    R_SUCCEEDED(nsGetFreeSpaceSize(NcmStorageId_SdCard, &left)) && all > 0 && left >= 0;
    nsExit();
    if (!ok) {
        BL_TRACE(BL_LOG_WARN, "core", "SD space query failed (total=%lld free=%lld)", (long long)all, (long long)left);
        return false;
    }
    *total = (u64)all;
    *free_bytes = (u64)left;
    BL_TRACE(BL_LOG_DEBUG, "core", "SD space: %llu free of %llu bytes", (unsigned long long)*free_bytes,
             (unsigned long long)*total);
    return true;
}
