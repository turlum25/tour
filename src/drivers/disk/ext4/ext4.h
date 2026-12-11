#ifndef EXT4_BRIDGE_H
#define EXT4_BRIDGE_H

#include <stdint.h>
#include <stddef.h>
#include "include/ext4.h"
#include "include/ext4_blockdev.h"
#include "../sata.h"
#include "../nvme.h"

#define SATA_DISK_SECTORS 1048576ULL
#define NVME_MAX_BLOCK_SIZE 4096
#define EXT4_PART_OFFSET 1048576ULL

static uint8_t sata_bdev_buf[512];
static uint8_t nvme_bdev_buf[NVME_MAX_BLOCK_SIZE];

uint8_t sata_mounted = 0;
uint8_t nvme_mounted = 0;

static int sata_bdev_open(struct ext4_blockdev *bdev)
{
    (void)bdev;
    return EOK;
}

static int sata_bdev_bread(struct ext4_blockdev *bdev, void *buf,
                           uint64_t blk_id, uint32_t blk_cnt)
{
    (void)bdev;

    uint8_t *dst = (uint8_t *)buf;

    for (uint32_t i = 0; i < blk_cnt; i++) {
        if (blk_id + i > 0xFFFFFFFFULL) {
            return EIO;
        }

        if (!sata_read_sector(&primary_sata_master,
                              (uint32_t)(blk_id + i),
                              dst + (i * 512u))) {
            return EIO;
        }
    }

    return EOK;
}

static int sata_bdev_bwrite(struct ext4_blockdev *bdev, const void *buf,
                            uint64_t blk_id, uint32_t blk_cnt)
{
    (void)bdev;

    const uint8_t *src = (const uint8_t *)buf;

    for (uint32_t i = 0; i < blk_cnt; i++) {
        if (blk_id + i > 0xFFFFFFFFULL) {
            return EIO;
        }

        if (!sata_write_sector(&primary_sata_master,
                               (uint32_t)(blk_id + i),
                               src + (i * 512u))) {
            return EIO;
        }
    }

    return EOK;
}

static int sata_bdev_close(struct ext4_blockdev *bdev)
{
    (void)bdev;
    return EOK;
}

static int nvme_bdev_open(struct ext4_blockdev *bdev)
{
    (void)bdev;
    return EOK;
}

static int nvme_bdev_bread(struct ext4_blockdev *bdev, void *buf,
                           uint64_t blk_id, uint32_t blk_cnt)
{
    (void)bdev;

    if (nvme_read(blk_id, blk_cnt, buf) != 0) {
        return EIO;
    }

    return EOK;
}

static int nvme_bdev_bwrite(struct ext4_blockdev *bdev, const void *buf,
                            uint64_t blk_id, uint32_t blk_cnt)
{
    (void)bdev;

    if (nvme_write(blk_id, blk_cnt, (void *)buf) != 0) {
        return EIO;
    }

    return EOK;
}

static int nvme_bdev_close(struct ext4_blockdev *bdev)
{
    (void)bdev;
    return EOK;
}

static struct ext4_blockdev_iface sata_iface = {
    .open = sata_bdev_open,
    .bread = sata_bdev_bread,
    .bwrite = sata_bdev_bwrite,
    .close = sata_bdev_close,
    .ph_bsize = 512,
    .ph_bcnt = SATA_DISK_SECTORS,
    .ph_bbuf = sata_bdev_buf,
};

static struct ext4_blockdev_iface nvme_iface = {
    .open = nvme_bdev_open,
    .bread = nvme_bdev_bread,
    .bwrite = nvme_bdev_bwrite,
    .close = nvme_bdev_close,
    .ph_bsize = 512,
    .ph_bcnt = 0,
    .ph_bbuf = nvme_bdev_buf,
};

static struct ext4_blockdev sata_bdev = {
    .bdif = &sata_iface,
    .part_offset = EXT4_PART_OFFSET,
    .part_size = (SATA_DISK_SECTORS * 512ULL) - EXT4_PART_OFFSET,
};

static struct ext4_blockdev nvme_bdev = {
    .bdif = &nvme_iface,
    .part_offset = EXT4_PART_OFFSET,
    .part_size = 0,
};

static inline int fs_mount(void)
{
    if (ext4_device_register(&sata_bdev, "sata0") != EOK) {
        return 0;
    }

    if (ext4_mount("sata0", "/sata/", false) != EOK) {
        return 0;
    }

    sata_mounted = 1;
    return 1;
}

static inline int fs_mount_nvme(void)
{
    if (!nvme_is_ready()) {
        if (nvme_init() != 0) {
            return 0;
        }
    }

    uint64_t sectors = nvme_get_capacity();
    uint32_t block_size = nvme_get_block_size();

    if (sectors == 0 || block_size < 512 ||
        block_size > NVME_MAX_BLOCK_SIZE) {
        return 0;
    }

    uint64_t capacity = sectors * (uint64_t)block_size;

    if (capacity <= EXT4_PART_OFFSET) {
        return 0;
    }

    nvme_iface.ph_bsize = block_size;
    nvme_iface.ph_bcnt = sectors;

    nvme_bdev.part_offset = EXT4_PART_OFFSET;
    nvme_bdev.part_size = capacity - EXT4_PART_OFFSET;

    if (ext4_device_register(&nvme_bdev, "nvme0") != EOK) {
        return 0;
    }

    if (ext4_mount("nvme0", "/nvme/", false) != EOK) {
        return 0;
    }

    nvme_mounted = 1;
    return 1;
}

static inline int fs_mount_all(void)
{
    int sata_ok = fs_mount();
    int nvme_ok = fs_mount_nvme();

    return sata_ok || nvme_ok;
}

static inline int fs_path_valid(const char *path)
{
    if (!path || path[0] != '/') {
        return 0;
    }

    if (path[1] == 's' && path[2] == 'a' &&
        path[3] == 't' && path[4] == 'a' &&
        (path[5] == '/' || path[5] == '\0')) {
        return sata_mounted;
    }

    if (path[1] == 'n' && path[2] == 'v' &&
        path[3] == 'm' && path[4] == 'e' &&
        (path[5] == '/' || path[5] == '\0')) {
        return nvme_mounted;
    }

    return 0;
}

static inline void fs_sync(void)
{
    if (sata_mounted) {
        ext4_cache_flush("/sata/");
    }

    if (nvme_mounted) {
        ext4_cache_flush("/nvme/");
    }
}

static inline int fs_write(const char *path, const void *data,
                           size_t len, int append)
{
    if (!fs_path_valid(path) || !data) {
        return 0;
    }

    ext4_file f;

    if (ext4_fopen(&f, path, append ? "ab" : "wb") != EOK) {
        return 0;
    }

    size_t written = 0;
    int rc = ext4_fwrite(&f, data, len, &written);

    ext4_fclose(&f);
    fs_sync();

    return (rc == EOK && written == len);
}

static inline int fs_read(const char *path, char *out_buf,
                          size_t max_len, size_t *out_read)
{
    if (!fs_path_valid(path) || !out_buf || max_len == 0) {
        return 0;
    }

    ext4_file f;

    if (ext4_fopen(&f, path, "rb") != EOK) {
        return 0;
    }

    size_t br = 0;
    int rc = ext4_fread(&f, out_buf, max_len - 1, &br);

    ext4_fclose(&f);

    if (rc != EOK) {
        return 0;
    }

    out_buf[br] = '\0';

    if (out_read) {
        *out_read = br;
    }

    return 1;
}

static inline int fs_read_at(const char *path, void *out_buf,
                             size_t max_len, size_t offset, size_t *out_read)
{
    if (!fs_path_valid(path) || !out_buf || max_len == 0) {
        return 0;
    }

    ext4_file f;

    if (ext4_fopen(&f, path, "rb") != EOK) {
        return 0;
    }

    if (offset > 0 && ext4_fseek(&f, (int64_t)offset, SEEK_SET) != EOK) {
        ext4_fclose(&f);
        return 0;
    }

    size_t br = 0;
    int rc = ext4_fread(&f, out_buf, max_len, &br);

    ext4_fclose(&f);

    if (rc != EOK) {
        return 0;
    }

    if (out_read) {
        *out_read = br;
    }

    return 1;
}


static inline int fs_mkdir(const char *path)
{
    if (!fs_path_valid(path)) {
        return 0;
    }

    int rc = ext4_dir_mk(path);
    fs_sync();

    return (rc == EOK);
}

static inline int fs_rm(const char *path)
{
    if (!fs_path_valid(path)) {
        return 0;
    }

    int rc = ext4_fremove(path);
    fs_sync();

    return (rc == EOK);
}

static inline int fs_rmdir(const char *path)
{
    if (!fs_path_valid(path)) {
        return 0;
    }

    int rc = ext4_dir_rm(path);
    fs_sync();

    return (rc == EOK);
}

#endif