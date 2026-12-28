/*
 * EPINOR Combined PS5 Payload: Account Activator + NP Fake Signin
 *
 * Based on earthonion/np-fake-signin and etaHEN / OffAct
 */

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#include "account_activator.h"
#include "notification.h"
#include "hmac_md5.h"

/* Generated headers from upstream templates */
#include "auth_dat.h"
#include "config_dat.h"

/* User & System Service declarations */
typedef struct { uint32_t priority; } OrbisUserServiceInitializeParams;

extern int32_t sceUserServiceInitialize(OrbisUserServiceInitializeParams *params);
extern int32_t sceUserServiceTerminate(void);
extern int32_t sceUserServiceGetForegroundUser(int32_t *userId);
extern int32_t sceUserServiceGetInitialUser(int32_t *userId);
extern int32_t sceSystemServiceParamGetInt(int32_t paramId, int32_t *value);

#define SCE_USER_SERVICE_ERROR_ALREADY_INITIALIZED ((int32_t)0x80960003)

/* Registry manager declarations */
extern int32_t sceRegMgrSetInt(uint32_t key, int32_t value);
extern int32_t sceRegMgrSetStr(uint32_t key, const char *value, size_t size);
extern int32_t sceRegMgrSetBin(uint32_t key, const void *value, size_t size);
extern int32_t sceRegMgrGetStr(uint32_t key, char *value, size_t size);
extern int32_t sceRegMgrGetInt(uint32_t key, int32_t *value);
extern int32_t sceRegMgrGetBin(uint32_t key, void *value, size_t size);

/* Registry keys from config.dat */
#define REG_KEY_USERNAME      125829632   /* offset 0x04, str 17 */
#define REG_KEY_ACCOUNT_ID    125830400   /* offset 0x100, bin 8 */
#define REG_KEY_EMAIL         125830656   /* offset 0x108, str 65 */
#define REG_KEY_NP_ENV        125874183   /* offset 0x177, str 17 */
#define REG_KEY_ONLINE_ID     125874188   /* offset 0x1AD, str 17 */
#define REG_KEY_COUNTRY       125874190   /* offset 0x1BE, str 3 */
#define REG_KEY_LANGUAGE      125874191   /* offset 0x1C1, str 6 */
#define REG_KEY_LOCALE        125874192   /* offset 0x1C7, str 36 */
#define REG_KEY_FLAG_1        125830144   /* offset 0x48, int */
#define REG_KEY_FLAG_2        125831168   /* offset 0x50, int */
#define REG_KEY_FLAG_3        125831424   /* offset 0x4C, int */
#define REG_KEY_FLAG_5C       125832960   /* offset 0x5C, int */
#define REG_KEY_FIELD_1F4     125874194   /* offset 0x1F4, int */
#define REG_KEY_SIGNIN_FLAG   125874185   /* offset 0x1F8, int - CRITICAL */
#define REG_KEY_FIELD_1FC     125874186   /* offset 0x1FC, int */
#define REG_KEY_NP_0xA4       125830912   /* offset 0xA4, int */
#define REG_KEY_NP_0xB4       125831936   /* offset 0xB4, int */
#define REG_KEY_NP_0xD0       125832704   /* offset 0xD0, int */
#define REG_KEY_NP_0xD4       125882625   /* offset 0xD4, int */
#define REG_KEY_NP_0xDC       125854723   /* offset 0xDC, int */
#define REG_KEY_NP_0xF4       125833216   /* offset 0xF4, int */
#define REG_KEY_EXT_0x1100    125874189   /* offset 0x1100, str 65 */
#define REG_KEY_EXT_0x1141    125874193   /* offset 0x1141, str 11 */
#define REG_KEY_EXT_0x114C    125874195   /* offset 0x114C, str 65 */

/* Runtime buffers */
static unsigned char cfg[8192];
static unsigned char acct_buf[224];
static unsigned char auth_buf[sizeof(auth_dat)];

/* HMAC-MD5 key for dat files */
static const uint8_t dat_hmac_key[16] = {
    0x28, 0x63, 0x2F, 0xA9, 0x6C, 0xCC, 0x59, 0x5E,
    0x20, 0x1F, 0x20, 0xCD, 0x77, 0xA1, 0x84, 0x45
};

static void patch_str(unsigned char *buf, int offset, const char *str, int max_len) {
    memset(buf + offset, 0, max_len);
    size_t len = strlen(str);
    if (len >= (size_t)max_len) len = max_len - 1;
    memcpy(buf + offset, str, len);
}

static void build_config(const char *username, const uint8_t *account_id) {
    patch_str(cfg, 0x04, username, 17);
    memcpy(cfg + 0x100, account_id, 8);
    patch_str(cfg, 0x1AD, username, 17);

    char country[3] = {0};
    memcpy(country, cfg + 0x1BE, 2);
    if (country[0] == 0) strcpy(country, "us");

    char np_email[65] = {0};
    snprintf(np_email, sizeof(np_email), "%.16s@a8.%.2s.np.playstation.net", username, country);

    patch_str(cfg, 0x108, np_email, 65);
    patch_str(cfg, 0x1100, np_email, 65);
}

static void build_account(const char *online_id, const uint8_t *account_id,
                          const char *country, const char *lang, const char *locale) {
    memset(acct_buf, 0, sizeof(acct_buf));
    uint32_t ver = 1;
    memcpy(acct_buf + 0x00, &ver, 4);
    memcpy(acct_buf + 0x08, account_id, 8);
    memset(acct_buf + 0x10, '0', 64);
    acct_buf[0x50] = 0x00;
    patch_str(acct_buf, 0x51, online_id, 15);
    patch_str(acct_buf, 0x65, "np", 8);
    acct_buf[0x6A] = 0x01;
    patch_str(acct_buf, 0x75, country, 2);
    patch_str(acct_buf, 0x80, lang, 2);
    patch_str(acct_buf, 0x88, locale, 8);
    memcpy(acct_buf + 0xB8, &ver, 4);

    char hex_hash[33] = {0};
    hmac_md5_hex(dat_hmac_key, sizeof(dat_hmac_key), acct_buf, 0xB8, hex_hash);
    memcpy(acct_buf + 0xC0, hex_hash, 32);
}

static void build_auth(void) {
    memcpy(auth_buf, auth_dat, sizeof(auth_buf));
    if (sizeof(auth_buf) >= 0x4B0) {
        uint32_t ver = 1;
        memcpy(auth_buf + 0x488, &ver, 4);
        char hex_hash[33] = {0};
        hmac_md5_hex(dat_hmac_key, sizeof(dat_hmac_key), auth_buf, 0x488, hex_hash);
        memcpy(auth_buf + 0x490, hex_hash, 32);
    }
}

static int write_file(const char *path, const unsigned char *data, size_t len) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;
    ssize_t written = write(fd, data, len);
    close(fd);
    return (written == (ssize_t)len) ? 0 : -1;
}

static int write_np_file(uint32_t userId, const char *fmt,
                         const unsigned char *data, size_t len) {
    char path[256];
    snprintf(path, sizeof(path), fmt, userId);
    return write_file(path, data, len);
}

static int write_np_files(uint32_t userId) {
    char dir[256];
    snprintf(dir, sizeof(dir), "/system_data/priv/home/%x", userId);
    mkdir(dir, 0755);
    snprintf(dir, sizeof(dir), "/system_data/priv/home/%x/np", userId);
    mkdir(dir, 0755);

    int rc = 0;
    if (write_np_file(userId, "/system_data/priv/home/%x/config.dat", cfg, sizeof(cfg)) != 0) rc = -1;
    if (write_np_file(userId, "/system_data/priv/home/%x/np/account.dat", acct_buf, sizeof(acct_buf)) != 0) rc = -1;
    if (write_np_file(userId, "/system_data/priv/home/%x/np/auth.dat", auth_buf, sizeof(auth_buf)) != 0) rc = -1;
    return rc;
}

static int write_registry_state(uint32_t off) {
    sceRegMgrSetStr(REG_KEY_EMAIL + off, (const char *)(cfg + 0x108), 65);
    sceRegMgrSetStr(REG_KEY_NP_ENV + off, (const char *)(cfg + 0x177), 17);
    sceRegMgrSetStr(REG_KEY_ONLINE_ID + off, (const char *)(cfg + 0x1AD), 17);
    sceRegMgrSetStr(REG_KEY_COUNTRY + off, (const char *)(cfg + 0x1BE), 3);
    sceRegMgrSetStr(REG_KEY_LANGUAGE + off, (const char *)(cfg + 0x1C1), 6);
    sceRegMgrSetStr(REG_KEY_LOCALE + off, (const char *)(cfg + 0x1C7), 36);

    int32_t val;
    memcpy(&val, cfg + 0x48, 4); sceRegMgrSetInt(REG_KEY_FLAG_1 + off, val);
    memcpy(&val, cfg + 0x50, 4); sceRegMgrSetInt(REG_KEY_FLAG_2 + off, val);
    memcpy(&val, cfg + 0x4C, 4); sceRegMgrSetInt(REG_KEY_FLAG_3 + off, val);
    memcpy(&val, cfg + 0x5C, 4); sceRegMgrSetInt(REG_KEY_FLAG_5C + off, val);
    memcpy(&val, cfg + 0x1F4, 4); sceRegMgrSetInt(REG_KEY_FIELD_1F4 + off, val);
    memcpy(&val, cfg + 0x1F8, 4);
    int signin_rc = sceRegMgrSetInt(REG_KEY_SIGNIN_FLAG + off, val);
    memcpy(&val, cfg + 0x1FC, 4); sceRegMgrSetInt(REG_KEY_FIELD_1FC + off, val);

    memcpy(&val, cfg + 0xA4, 4); sceRegMgrSetInt(REG_KEY_NP_0xA4 + off, val);
    memcpy(&val, cfg + 0xB4, 4); sceRegMgrSetInt(REG_KEY_NP_0xB4 + off, val);
    memcpy(&val, cfg + 0xD0, 4); sceRegMgrSetInt(REG_KEY_NP_0xD0 + off, val);
    memcpy(&val, cfg + 0xD4, 4); sceRegMgrSetInt(REG_KEY_NP_0xD4 + off, val);
    memcpy(&val, cfg + 0xDC, 4); sceRegMgrSetInt(REG_KEY_NP_0xDC + off, val);
    memcpy(&val, cfg + 0xF4, 4); sceRegMgrSetInt(REG_KEY_NP_0xF4 + off, val);

    if (cfg[0x1100] != 0)
        sceRegMgrSetStr(REG_KEY_EXT_0x1100 + off, (const char *)(cfg + 0x1100), 65);
    if (cfg[0x1141] != 0)
        sceRegMgrSetStr(REG_KEY_EXT_0x1141 + off, (const char *)(cfg + 0x1141), 11);
    if (cfg[0x114C] != 0)
        sceRegMgrSetStr(REG_KEY_EXT_0x114C + off, (const char *)(cfg + 0x114C), 65);
    return signin_rc;
}

static void base64_encode_u64_le(uint64_t val, char out[13]) {
    static const char b64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint8_t in[8];
    for (int i = 0; i < 8; i++) {
        in[i] = (uint8_t)((val >> (i * 8)) & 0xFF);
    }

    out[0]  = b64[(in[0] >> 2) & 0x3F];
    out[1]  = b64[((in[0] & 0x03) << 4) | ((in[1] >> 4) & 0x0F)];
    out[2]  = b64[((in[1] & 0x0F) << 2) | ((in[2] >> 6) & 0x03)];
    out[3]  = b64[in[2] & 0x3F];

    out[4]  = b64[(in[3] >> 2) & 0x3F];
    out[5]  = b64[((in[3] & 0x03) << 4) | ((in[4] >> 4) & 0x0F)];
    out[6]  = b64[((in[4] & 0x0F) << 2) | ((in[5] >> 6) & 0x03)];
    out[7]  = b64[in[5] & 0x3F];

    out[8]  = b64[(in[6] >> 2) & 0x3F];
    out[9]  = b64[((in[6] & 0x03) << 4) | ((in[7] >> 4) & 0x0F)];
    out[10] = b64[(in[7] & 0x0F) << 2];
    out[11] = '=';
    out[12] = '\0';
}

static int dump_account_info(const char *username, int account_numb,
                             uint32_t user_id, uint64_t account_id,
                             const char *account_id_b64,
                             const char *country, const char *lang,
                             const char *locale, int *usb_written) {
    char info[1024];
    int n = snprintf(info, sizeof(info),
        "=== Kacper's PS5 Account Activator ===\n"
        "Username       : %s\n"
        "Profile Slot   : %d\n"
        "User ID (Hex)  : 0x%08x\n"
        "User ID (Dec)  : %u\n"
        "Account ID Hex : %016" PRIx64 "\n"
        "Account ID Dec : %" PRIu64 "\n"
        "Account ID B64 : %s\n"
        "Region         : %s / %s (%s)\n"
        "Save Path      : /user/home/%x/savedata\n"
        "NP Home Path   : /system_data/priv/home/%x\n",
        username, account_numb,
        user_id, user_id,
        account_id, account_id,
        account_id_b64,
        country, lang, locale,
        user_id, user_id);

    if (n <= 0) return -1;
    size_t len = (size_t)n < sizeof(info) ? (size_t)n : sizeof(info) - 1;

    fputs(info, stdout);
    fflush(stdout);

    int data_rc = write_file("/data/ps5_account_info.txt",
                             (const unsigned char *)info, len);

    *usb_written = 0;
    struct stat mnt_st;
    if (stat("/mnt", &mnt_st) == 0) {
        for (int i = 0; i < 4; i++) {
            char usb_dir[32];
            char usb_path[64];
            struct stat usb_st;
            snprintf(usb_dir, sizeof(usb_dir), "/mnt/usb%d", i);
            if (stat(usb_dir, &usb_st) == 0 && usb_st.st_dev != mnt_st.st_dev) {
                snprintf(usb_path, sizeof(usb_path),
                         "/mnt/usb%d/ps5_account_info.txt", i);
                if (write_file(usb_path, (const unsigned char *)info, len) == 0) {
                    *usb_written = 1;
                    break;
                }
            }
        }
    }

    return data_rc;
}

static int is_already_fake_signed_in(uint32_t user_id, int account_numb) {
    if (account_numb < 1) return 0;
    uint32_t slot_off = (uint32_t)(account_numb - 1) * 0x10000;
    char online_id[17] = {0};
    if (sceRegMgrGetStr(REG_KEY_ONLINE_ID + slot_off, online_id, sizeof(online_id)) != 0 ||
        online_id[0] == '\0') {
        return 0;
    }

    char path[256];
    struct stat st;
    snprintf(path, sizeof(path), "/system_data/priv/home/%x/np/account.dat", user_id);
    if (stat(path, &st) != 0 || st.st_size != (off_t)sizeof(acct_buf)) return 0;

    snprintf(path, sizeof(path), "/system_data/priv/home/%x/np/auth.dat", user_id);
    if (stat(path, &st) != 0 || st.st_size != (off_t)sizeof(auth_buf)) return 0;

    return 1;
}

static int set_registry_from_config(int account_numb) {
    if (account_numb < 1) return -1;
    uint32_t slot_off = (uint32_t)(account_numb - 1) * 0x10000;
    return write_registry_state(slot_off);
}

int main(void) {
    OrbisUserServiceInitializeParams params = { .priority = 0x2bc };
    int32_t init_rc = sceUserServiceInitialize(&params);
    int did_init = (init_rc == 0);
    if (init_rc != 0 && init_rc != SCE_USER_SERVICE_ERROR_ALREADY_INITIALIZED) {
        char err_msg[128];
        snprintf(err_msg, sizeof(err_msg), "UserService init failed (0x%x)", (unsigned)init_rc);
        notify_epinor(err_msg);
        return 1;
    }

    char username[USERNAME_MAX] = {0};
    int activated_changed = 0;
    int error_code = 0;
    int32_t user_id = 0;
    int account_numb = 0;
    uint64_t account_id = 0;

    if (sceUserServiceGetForegroundUser(&user_id) != 0 || user_id == -1 || user_id == 0) {
        if (sceUserServiceGetInitialUser(&user_id) != 0 || user_id == -1 || user_id == 0) {
            notify_epinor("Failed to get active user!");
            if (did_init) sceUserServiceTerminate();
            return 1;
        }
    }

    /* Step 1: Ensure foreground account is activated */
    if (account_activator_run(username, &activated_changed, &error_code,
                              &account_numb, &account_id) != 0) {
        char err_msg[128];
        snprintf(err_msg, sizeof(err_msg), "Activation Failed (Err: %d)", error_code);
        notify_epinor(err_msg);
        if (did_init) sceUserServiceTerminate();
        return 1;
    }

    int already_signed_in = (!activated_changed) &&
                            is_already_fake_signed_in((uint32_t)user_id, account_numb);

    /* Step 2: Detect region from system language (always write NP files + registry
     * so stale/expired PSN registry flags never cause a false skip;
     * existing non-zero Account ID is preserved by account_activator_run above). */
    struct { const char *country; const char *lang; const char *locale; } region = {"us", "en", "en-US"};
    int32_t sys_lang = 1;
    if (sceSystemServiceParamGetInt(1 /* LANG */, &sys_lang) == 0) {
        switch (sys_lang) {
            case  0: region = (typeof(region)){"jp","ja","ja-JP"}; break;
            case  1: region = (typeof(region)){"us","en","en-US"}; break;
            case  2: region = (typeof(region)){"fr","fr","fr-FR"}; break;
            case  3: region = (typeof(region)){"es","es","es-ES"}; break;
            case  4: region = (typeof(region)){"de","de","de-DE"}; break;
            case  5: region = (typeof(region)){"it","it","it-IT"}; break;
            case  6: region = (typeof(region)){"nl","nl","nl-NL"}; break;
            case  7: region = (typeof(region)){"pt","pt","pt-PT"}; break;
            case  8: region = (typeof(region)){"ru","ru","ru-RU"}; break;
            case  9: region = (typeof(region)){"kr","ko","ko-KR"}; break;
            case 10: region = (typeof(region)){"tw","zh","zh-TW"}; break;
            case 11: region = (typeof(region)){"cn","zh","zh-CN"}; break;
            case 12: region = (typeof(region)){"fi","fi","fi-FI"}; break;
            case 13: region = (typeof(region)){"se","sv","sv-SE"}; break;
            case 14: region = (typeof(region)){"dk","da","da-DK"}; break;
            case 15: region = (typeof(region)){"no","no","no-NO"}; break;
            case 16: region = (typeof(region)){"pl","pl","pl-PL"}; break;
            case 17: region = (typeof(region)){"br","pt","pt-BR"}; break;
            case 18: region = (typeof(region)){"gb","en","en-GB"}; break;
            case 19: region = (typeof(region)){"tr","tr","tr-TR"}; break;
            case 20: region = (typeof(region)){"mx","es","es-MX"}; break;
            case 21: region = (typeof(region)){"sa","ar","ar-SA"}; break;
            case 22: region = (typeof(region)){"ca","fr","fr-CA"}; break;
            case 23: region = (typeof(region)){"cz","cs","cs-CZ"}; break;
            case 24: region = (typeof(region)){"hu","hu","hu-HU"}; break;
            case 25: region = (typeof(region)){"gr","el","el-GR"}; break;
            case 26: region = (typeof(region)){"ro","ro","ro-RO"}; break;
            case 27: region = (typeof(region)){"th","th","th-TH"}; break;
            case 28: region = (typeof(region)){"vn","vi","vi-VN"}; break;
            case 29: region = (typeof(region)){"id","id","id-ID"}; break;
        }
    }

    /* Step 3: Build & Write NP files and Registry */
    memcpy(cfg, config_dat, sizeof(cfg));
    patch_str(cfg, 0x1BE, region.country, 3);
    patch_str(cfg, 0x1C1, region.lang, 6);
    patch_str(cfg, 0x1C7, region.locale, 36);

    build_config(username, (const uint8_t *)&account_id);
    build_account(username, (const uint8_t *)&account_id, region.country, region.lang, region.locale);
    build_auth();

    int file_rc = write_np_files((uint32_t)user_id);
    int reg_rc  = set_registry_from_config(account_numb);

    if (file_rc != 0 || reg_rc != 0) {
        char err_msg[160];
        snprintf(err_msg, sizeof(err_msg), "Fake Sign-in failed (file=%d reg=0x%x)", file_rc, (unsigned)reg_rc);
        notify_epinor(err_msg);
        if (did_init) sceUserServiceTerminate();
        return 1;
    }

    /* Step 4: Encode Base64 Account ID, dump info to /data (+ USB if mounted), and notify */
    char account_id_b64[13] = {0};
    base64_encode_u64_le(account_id, account_id_b64);

    int usb_written = 0;
    dump_account_info(username, account_numb, (uint32_t)user_id, account_id,
                      account_id_b64, region.country, region.lang, region.locale,
                      &usb_written);

    const char *header;
    if (activated_changed) {
        header = "Activated + Fake Signed in! Reboot once to apply.";
    } else if (already_signed_in) {
        header = "Already Active & Signed in (No reboot needed)";
    } else {
        header = "Fake Sign-in applied! Reboot once to apply.";
    }

    char msg[512];
    snprintf(msg, sizeof(msg),
             "%s\nUser: %s (UID: %x)\nAccID: %016" PRIx64 "\nAccID B64: %s\nSaved: /data/ps5_account_info.txt%s",
             header, username, (unsigned)user_id, account_id, account_id_b64,
             usb_written ? " + USB" : "");
    notify_epinor(msg);

    if (did_init) sceUserServiceTerminate();
    return 0;
}
