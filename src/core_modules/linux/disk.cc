/*
 * Copyright 2025 Toni500git
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 * disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 * following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 * products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS” AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include "platform.hpp"
#if CF_LINUX || CF_ANDROID

#  include <mntent.h>
#  include <sys/stat.h>
#  include <sys/statvfs.h>
#  include <unistd.h>

#  include <cstdio>

#  include "core_modules.hh"
#  include "libcufetch/common.hh"
#  include "libcufetch/config.hh"
#  include "switch_fnv1a.hpp"
#  include "util/files.hpp"
#  include "util/strings.hpp"

// https://github.com/fastfetch-cli/fastfetch/blob/dev/src/detection/disk/disk_linux.c
static bool is_physical_device(const mntent* device)
{
#  if !CF_ANDROID  // On Android, `/dev` is not accessible, so that the following checks always fail

    // Always show the root path
    if (strcmp(device->mnt_dir, "/") == 0)
        return true;

    if (strcmp(device->mnt_fsname, "none") == 0)
        return false;

    // DrvFs is a filesystem plugin to WSL that was designed to support interop between WSL and the Windows filesystem.
    if (strcmp(device->mnt_type, "9p") == 0)
        return std::string_view(device->mnt_opts).find("aname=drvfs") != std::string_view::npos;

    // ZFS pool
    if (strcmp(device->mnt_type, "zfs") == 0)
        return true;

    // Pseudo filesystems don't have a device in /dev
    if (!has_start(device->mnt_fsname, "/dev/"))
        return false;

    // #731
    if (strcmp(device->mnt_type, "bcachefs") == 0)
        return true;

    if (has_start(device->mnt_fsname + 5, "loop") ||  // Ignore loop devices
        has_start(device->mnt_fsname + 5, "ram") ||   // Ignore ram devices
        has_start(device->mnt_fsname + 5, "fd")       // Ignore fd devices
    )
        return false;

    struct stat device_stat;
    if (stat(device->mnt_fsname, &device_stat) != 0)
        return false;

    // Ignore all devices that are not block devices
    if (!S_ISBLK(device_stat.st_mode))
        return false;

#  else

    // Pseudo filesystems don't have a device in /dev
    if (!has_start(device->mnt_fsname, "/dev/"))
        return false;

    if (has_start(device->mnt_fsname + 5, "loop") ||  // Ignore loop devices
        has_start(device->mnt_fsname + 5, "ram") ||   // Ignore ram devices
        has_start(device->mnt_fsname + 5, "fd")       // Ignore fd devices
    )
        return false;

    // https://source.android.com/docs/core/ota/apex?hl=zh-cn
    if (has_start(device->mnt_dir, "/apex/"))
        return false;

#  endif  // !CF_ANDROID

    return true;
}

static bool is_removable(const mntent* device)
{
    if (!has_start(device->mnt_fsname, "/dev/"))
        return false;

    //                                                                          like device->mnt_fsname.substr(5);
    std::string sys_block_partition{ fmt::format("/sys/class/block/{}", (device->mnt_fsname + "/dev/"_len)) };
    // check if it's like /dev/sda1
    if (sys_block_partition.back() >= '0' && sys_block_partition.back() <= '9')
        sys_block_partition.pop_back();

    return read_by_syspath(sys_block_partition + "/removable") == "1";
}

static int get_disk_type(const mntent* device)
{
#  if CF_LINUX
    int ret = 0;

    if (has_start(device->mnt_dir, "/boot") || has_start(device->mnt_dir, "/efi"))
        ret = DISK_VOLUME_TYPE_HIDDEN;
    else if (is_removable(device))
        ret = DISK_VOLUME_TYPE_EXTERNAL;
    else
        ret = DISK_VOLUME_TYPE_REGULAR;

    if (hasmntopt(device, MNTOPT_RO))
        ret |= DISK_VOLUME_TYPE_READ_ONLY;

    return ret;
#  else  // CF_ANDROID
    if (strcmp(device->mnt_dir, "/") == 0 || strcmp(device->mnt_dir, "/storage/emulated") == 0)
        return DISK_VOLUME_TYPE_REGULAR;

    if (has_start(device->mnt_dir, "/mnt/media_rw/"))
        return DISK_VOLUME_TYPE_EXTERNAL;

    return DISK_VOLUME_TYPE_HIDDEN;
#  endif
}

static std::string format_auto_query_string(std::string str, const struct mntent* device)
{
    replace_str(str, "%1", device->mnt_dir);
    replace_str(str, "%2", device->mnt_fsname);
    replace_str(str, "%3", device->mnt_type);

    replace_str(str, "%4", fmt::format("$<disk({}).total>", device->mnt_dir));
    replace_str(str, "%5", fmt::format("$<disk({}).free>", device->mnt_dir));
    replace_str(str, "%6", fmt::format("$<disk({}).used>", device->mnt_dir));
    replace_str(str, "%7", fmt::format("$<disk({}).used_perc>", device->mnt_dir));
    replace_str(str, "%8", fmt::format("$<disk({}).free_perc>", device->mnt_dir));

    return str;
}

static struct mntent* get_disk_info(const callback_info_t* callback_info)
{
    if (callback_info->module_args->name != "disk" ||
        (callback_info->module_args->name == "disk" && callback_info->module_args->value.empty()))
        die("Module disk doesn't have an argmument to the path/device to query");

    const std::string& path = callback_info->module_args->value;
    if (access(path.c_str(), F_OK) != 0 || !g_mounts_file)
        die("Failed to query disk at path: '{}'", path);

    struct mntent* device;
    while ((device = getmntent(g_mounts_file)))
    {
        debug("device->mnt_dir = {:<50} && device->mnt_fsname = {}", device->mnt_dir, device->mnt_fsname);
        if (path == device->mnt_dir || path == device->mnt_fsname)
            break;
    }

    rewind(g_mounts_file);
    return device;
}

static bool get_disk_usage_info(const callback_info_t* callback_info, struct statvfs* fs)
{
    struct mntent*     device   = get_disk_info(callback_info);
    const std::string& path     = callback_info->module_args->value;
    const std::string& statpath = (has_start(path, "/dev") && device) ? device->mnt_dir : path;

    return (statvfs(statpath.c_str(), fs) == 0);
}

// don't get confused by the name pls
MODFUNC(disk_fsname)
{
    mntent* d = get_disk_info(callback_info);
    return d ? d->mnt_type : MAGIC_LINE;
}

MODFUNC(disk_device)
{
    mntent* d = get_disk_info(callback_info);
    return d ? d->mnt_fsname : MAGIC_LINE;
}

MODFUNC(disk_mountdir)
{
    mntent* d = get_disk_info(callback_info);
    return d ? d->mnt_dir : MAGIC_LINE;
}

MODFUNC(disk_types)
{
    mntent* d = get_disk_info(callback_info);
    if (!d)
        return MAGIC_LINE;

    const int   types = get_disk_type(d);
    std::string str;
    if (types & DISK_VOLUME_TYPE_EXTERNAL)
        str += "External, ";
    if (types & DISK_VOLUME_TYPE_HIDDEN)
        str += "Hidden, ";
    if (types & DISK_VOLUME_TYPE_READ_ONLY)
        str += "Read-only, ";

    if (!str.empty())
        str.erase(str.length() - 2);

    return str;
}

static int g_auto_disks_types = 0;
MODFUNC(auto_disk)
{
    const ConfigBase&  config         = callback_info->parse_args.config;
    const std::string& auto_disks_fmt = config.GetValueStr("auto.disk.fmt", "${auto}Disk (%1): $<disk(%1)>");

    if (g_auto_disks_types == 0)
    {
        for (const std::string& str :
             config.GetValueArrayStr("auto.disk.display-types", { "external", "regular", "read-only" }))
        {
            switch (fnv1a16::hash(str))
            {
                case "removable"_fnv1a16:  // deprecated
                case "external"_fnv1a16:   g_auto_disks_types |= DISK_VOLUME_TYPE_EXTERNAL; break;
                case "regular"_fnv1a16:    g_auto_disks_types |= DISK_VOLUME_TYPE_REGULAR; break;
                case "read-only"_fnv1a16:  g_auto_disks_types |= DISK_VOLUME_TYPE_READ_ONLY; break;
                case "hidden"_fnv1a16:     g_auto_disks_types |= DISK_VOLUME_TYPE_HIDDEN; break;
            }
        }
    }

    long old_position = ftell(g_mounts_file);
    if (old_position == -1L)
        die("Failed to get initial file position");

    struct mntent* device;
    while ((device = getmntent(g_mounts_file)))
    {
        if (!is_physical_device(device))
            continue;

        if (!(g_auto_disks_types & get_disk_type(device)))
            continue;

        old_position = ftell(g_mounts_file);
        if (old_position == -1L)
            break;

        debug("AUTO: device->mnt_dir = {} && device->mnt_fsname = {}", device->mnt_dir, device->mnt_fsname);
        callback_info->parse_args.no_more_reset = false;
        callback_info->parse_args.tmp_layout.push_back(
            parse(format_auto_query_string(auto_disks_fmt, device), callback_info->parse_args));
        if (fseek(g_mounts_file, old_position, SEEK_SET) == -1)
            die("Failed to seek back to saved position");
    }
    return "";
}

double disk_total(const callback_info_t* callback_info)
{
    struct statvfs fs;
    if (!get_disk_usage_info(callback_info, &fs))
        return 0;

    return static_cast<double>(fs.f_blocks * fs.f_frsize);
}

double disk_free(const callback_info_t* callback_info)
{
    struct statvfs fs;
    if (!get_disk_usage_info(callback_info, &fs))
        return 0;

    return static_cast<double>(fs.f_bfree * fs.f_frsize);
}

double disk_used(const callback_info_t* callback_info)
{
    return disk_total(callback_info) - disk_free(callback_info);
}

#endif
