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

#include <mntent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>

#include "config.hpp"
#include "core_modules.hh"
#include "libcufetch/common.hh"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "util/files.hpp"
#include "util/strings.hpp"

// https://github.com/fastfetch-cli/fastfetch/blob/dev/src/detection/disk/disk_linux.c
static bool is_physical_device(const mntent* device)
{
#if !CF_ANDROID  // On Android, `/dev` is not accessible, so that the following checks always fail

    // Always show the root path
    if (strcmp(device->mnt_dir, "/") == 0)
        return true;

    if (strcmp(device->mnt_fsname, "none") == 0)
        return false;

    // DrvFs is a filesystem plugin to WSL that was designed to support interop between WSL and the Windows filesystem.
    if (strcmp(device->mnt_type, "9p") == 0)
        return strstr(device->mnt_opts, "aname=drvfs") != nullptr;

    // ZFS pool
    if (strcmp(device->mnt_type, "zfs") == 0)
        return true;

    // Pseudo filesystems don't have a device in /dev
    if (strncmp(device->mnt_fsname, "/dev/", "/dev/"_len) != 0)
        return false;

    // #731
    if (strcmp(device->mnt_type, "bcachefs") == 0)
        return true;

    if (strncmp(device->mnt_fsname + 5, "loop", "loop"_len) == 0 ||  // Ignore loop devices
        strncmp(device->mnt_fsname + 5, "ram", "ram"_len) == 0 ||    // Ignore ram devices
        strncmp(device->mnt_fsname + 5, "fd", "fd"_len) == 0         // Ignore fd devices
    )
        return false;

    struct stat device_stat;
    if (stat(device->mnt_fsname, &device_stat) != 0)
        return false;

    // Ignore all devices that are not block devices
    if (!S_ISBLK(device_stat.st_mode))
        return false;

#else

    // Pseudo filesystems don't have a device in /dev
    if (strncmp(device->mnt_fsname, "/dev/", "/dev/"_len) != 0)
        return false;

    if (strncmp(device->mnt_fsname + 5, "loop", "loop"_len) == 0 ||  // Ignore loop devices
        strncmp(device->mnt_fsname + 5, "ram", "ram"_len) == 0 ||    // Ignore ram devices
        strncmp(device->mnt_fsname + 5, "fd", "fd"_len) == 0         // Ignore fd devices
    )
        return false;

    // https://source.android.com/docs/core/ota/apex?hl=zh-cn
    if (strncmp(device->mnt_dir, "/apex/", "/apex/"_len) == 0)
        return false;

#endif  // !CF_ANDROID

    return true;
}

static bool is_removable(const mntent* device)
{
    if (strncmp(device->mnt_fsname, "/dev/", "/dev/"_len) != 0)
        return false;

    //                                                                          like device->mnt_fsname.substr(5);
    std::string sys_block_partition{ fmt::format("/sys/class/block/{}", (device->mnt_fsname + "/dev/"_len)) };
    // check if it's like /dev/sda1
    if (sys_block_partition.back() >= '0' && sys_block_partition.back() <= '9')
        sys_block_partition.pop_back();

    return read_by_syspath((sys_block_partition + "/removable").c_str()) == "1";
}

static int get_disk_type(const mntent* device)
{
#if CF_LINUX
    int ret = 0;

    if (strncmp(device->mnt_dir, "/boot", "/boot"_len) == 0 || strncmp(device->mnt_dir, "/efi", "/efi"_len) == 0)
        ret = DISK_VOLUME_TYPE_HIDDEN;
    else if (is_removable(device))
        ret = DISK_VOLUME_TYPE_EXTERNAL;
    else
        ret = DISK_VOLUME_TYPE_REGULAR;

    if (hasmntopt(device, MNTOPT_RO))
        ret |= DISK_VOLUME_TYPE_READ_ONLY;

    return ret;
#else  // CF_ANDROID
    if (strcmp(device->mnt_dir, "/") == 0 || strcmp(device->mnt_dir, "/storage/emulated") == 0)
        return DISK_VOLUME_TYPE_REGULAR;

    if (strncmp(device->mnt_dir, "/mnt/media_rw/", "/mnt/media_rw/"_len) == 0)
        return DISK_VOLUME_TYPE_EXTERNAL;

    return DISK_VOLUME_TYPE_HIDDEN;
#endif
}

static std::string format_auto_query_string(std::string str, const struct mntent* device)
{
    replace_str(str, "%1", device->mnt_dir);
    replace_str(str, "%2", device->mnt_fsname);
    replace_str(str, "%3", device->mnt_type);

    replace_str(str, "%4", fmt::format("$<disk({}).total>", device->mnt_dir));
    replace_str(str, "%5", fmt::format("$<disk({}).free>", device->mnt_dir));
    replace_str(str, "%6", fmt::format("$<disk({}).used>", device->mnt_dir));
    replace_str(str, "%7", fmt::format("$<disk({}).used.perc>", device->mnt_dir));
    replace_str(str, "%8", fmt::format("$<disk({}).free.perc>", device->mnt_dir));

    return str;
}

// The mount entry of the disk(path) argument, or nullptr if it isn't a mount point or a device in /proc/mounts
static Result<struct mntent*> get_disk_info(const callback_info_t* callback_info)
{
    if (callback_info->module_args->name != "disk" || callback_info->module_args->value.empty())
        return Err("no path or device to query, as in $<disk(/)>");

    const std::string& path = callback_info->module_args->value;
    if (access(path.c_str(), F_OK) != 0 || !g_mounts_file)
        return Err("failed to query the disk at '{}'", path);

    struct mntent* device;
    while ((device = getmntent(g_mounts_file)))
    {
        debug("device->mnt_dir = {:<50} && device->mnt_fsname = {}", device->mnt_dir, device->mnt_fsname);
        if (path == device->mnt_dir || path == device->mnt_fsname)
            break;
    }

    if (fseek(g_mounts_file, 0, SEEK_SET) != 0)
        return Ok(nullptr);
    return Ok(device);
}

static Result<> get_disk_usage_info(const callback_info_t* callback_info, struct statvfs* fs)
{
    const struct mntent* device   = TRY_GET(get_disk_info(callback_info));
    const std::string&   path     = callback_info->module_args->value;
    const std::string&   statpath = (path.starts_with("/dev") && device) ? device->mnt_dir : path;

    if (statvfs(statpath.c_str(), fs) != 0)
        return Err("statvfs() failed on {}", statpath);
    return Ok();
}

// don't get confused by the name pls
MODFUNC(disk_fsname)
{
    const mntent* d = TRY_GET(get_disk_info(cb_info));
    if (!d)
        return Err("{} not found in /proc/mounts", cb_info->module_args->value);

    return Ok(d->mnt_type);
}

MODFUNC(disk_device)
{
    const mntent* d = TRY_GET(get_disk_info(cb_info));
    if (!d)
        return Err("{} not found in /proc/mounts", cb_info->module_args->value);

    return Ok(d->mnt_fsname);
}

MODFUNC(disk_mountdir)
{
    const mntent* d = TRY_GET(get_disk_info(cb_info));
    if (!d)
        return Err("{} not found in /proc/mounts", cb_info->module_args->value);

    return Ok(d->mnt_dir);
}

MODFUNC(disk_types)
{
    const mntent* d = TRY_GET(get_disk_info(cb_info));
    if (!d)
        return Err("{} not found in /proc/mounts", cb_info->module_args->value);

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

    return Ok(str);
}

static int g_auto_disks_types = 0;
MODFUNC(auto_disk)
{
    const std::string& auto_disks_fmt =
        g_config->GetValue<std::string>("auto.disk.fmt", "${auto}Disk (%1): $<disk(%1)>", true);

    if (g_auto_disks_types == 0)
    {
        for (const std::string& str :
             g_config->GetValueArrayStr("auto.disk.display-types", { "external", "regular", "read-only" }))
        {
            switch (fnv1a32::hash(str))
            {
                case "removable"_fnv1a32:  // deprecated
                case "external"_fnv1a32:   g_auto_disks_types |= DISK_VOLUME_TYPE_EXTERNAL; break;
                case "regular"_fnv1a32:    g_auto_disks_types |= DISK_VOLUME_TYPE_REGULAR; break;
                case "read-only"_fnv1a32:  g_auto_disks_types |= DISK_VOLUME_TYPE_READ_ONLY; break;
                case "hidden"_fnv1a32:     g_auto_disks_types |= DISK_VOLUME_TYPE_HIDDEN; break;
                default:                   break;
            }
        }
    }

    long old_position = ftell(g_mounts_file);
    if (old_position == -1L)
        return Err("ftell() failed on /proc/mounts");

    parse_args_t&  parse_args = cb_info->parse_args;
    const bool     hide_line  = parse_args.hide_line;
    bool           any_disk   = false;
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
        any_disk                 = true;
        parse_args.no_more_reset = false;
        parse_args.hide_line     = false;
        std::string line         = parse(format_auto_query_string(auto_disks_fmt, device), parse_args);
        // a failed module drops only its own disk
        if (!parse_args.hide_line)
            parse_args.tmp_layout.push_back(std::move(line));
        if (fseek(g_mounts_file, old_position, SEEK_SET) == -1)
            return Err("fseek() failed on /proc/mounts");
    }
    // the disks replace the line, so it goes if they all failed
    parse_args.hide_line = hide_line || (any_disk && parse_args.tmp_layout.empty());
    return Ok("");
}

MODFUNC2(double, disk_total)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_blocks * fs.f_frsize));
}

MODFUNC2(double, disk_free)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_bfree * fs.f_frsize));
}

MODFUNC2(double, disk_used)
{
    return Ok(TRY_GET(disk_total(cb_info)) - TRY_GET(disk_free(cb_info)));
}
