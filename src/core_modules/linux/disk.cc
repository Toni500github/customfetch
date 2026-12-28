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
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "config.hpp"
#include "core_modules.hh"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "libcufetch/parse.hh"
#include "platform.hpp"
#include "util/context.hpp"
#include "util/files.hpp"
#include "util/result.hpp"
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

    // https://github.com/fastfetch-cli/fastfetch/issues/731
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

#if CF_LINUX
static bool is_removable(const mntent* device)
{
    if (strncmp(device->mnt_fsname, "/dev/", "/dev/"_len) != 0)
        return false;

    //                                                                 like device->mnt_fsname.substr(5);
    std::string sys_block{ fmt::format("/sys/class/block/{}", (device->mnt_fsname + "/dev/"_len)) };
    // a partition's folder is in its disk's
    if (access((sys_block + "/partition").c_str(), F_OK) == 0)
        sys_block += "/..";

    return read_by_syspath((sys_block + "/removable").c_str()) == "1";
}
#endif

static GeneralContext<DiskType> get_disk_type(const mntent* device)
{
    GeneralContext<DiskType> types;
#if CF_LINUX
    if (strncmp(device->mnt_dir, "/boot", "/boot"_len) == 0 || strncmp(device->mnt_dir, "/efi", "/efi"_len) == 0)
        types.Set(DiskType::Hidden);
    else if (is_removable(device))
        types.Set(DiskType::External);
    else
        types.Set(DiskType::Regular);

    if (hasmntopt(device, MNTOPT_RO))
        types.Set(DiskType::ReadOnly);
#else  // CF_ANDROID
    if (strcmp(device->mnt_dir, "/") == 0 || strcmp(device->mnt_dir, "/storage/emulated") == 0)
        types.Set(DiskType::Regular);
    else if (strncmp(device->mnt_dir, "/mnt/media_rw/", "/mnt/media_rw/"_len) == 0)
        types.Set(DiskType::External);
    else
        types.Set(DiskType::Hidden);
#endif
    return types;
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

// Where getmntent_r() puts the text of an entry, whose options alone can take 4096.
// getmntent() has one for all the threads
using mount_buf_t = std::array<char, 8192>;

// This frame's /proc/mounts for getmntent_r(). Every caller reads it from the start, also while another one is
static std::unique_ptr<std::FILE, int (*)(std::FILE*)> open_mounts()
{
    const std::string& text = read_proc_file("/proc/mounts");
    return { fmemopen(const_cast<char*>(text.data()), text.size(), "r"), fclose };
}

// The mount entry of the disk(path) argument, which is a mount point or a device. Its fields point into `buf`
static Result<mntent> get_disk_info(const callback_info_t* callback_info, mount_buf_t& buf)
{
    if (callback_info->module_args[0].name != "disk" || callback_info->module_args[0].value.empty())
        return Err("no path or device to query, as in $<disk(/)>");

    const std::string& path   = callback_info->module_args[0].value;
    const auto&        mounts = open_mounts();
    if (access(path.c_str(), F_OK) != 0 || !mounts)
        return Err("failed to query the disk at '{}'", path);

    mntent device;
    while (getmntent_r(mounts.get(), &device, buf.data(), sizeof(buf)))
    {
        debug("device.mnt_dir = {:<50} && device.mnt_fsname = {}", device.mnt_dir, device.mnt_fsname);
        if (path == device.mnt_dir || path == device.mnt_fsname)
            return Ok(device);
    }

    return Err("{} not found in /proc/mounts", path);
}

static Result<> get_disk_usage_info(const callback_info_t* callback_info, struct statvfs* fs)
{
    mount_buf_t           buf;
    const Result<mntent>& device   = get_disk_info(callback_info, buf);
    const std::string&    path     = callback_info->module_args[0].value;
    const std::string&    statpath = (path.starts_with("/dev") && device.ok()) ? device.get().mnt_dir : path;

    // Any folder works, even if it isn't a mount point
    if (statvfs(statpath.c_str(), fs) == 0)
        return Ok();
    if (!device.ok())
        return Err(device.error_v());
    return Err("statvfs() failed on {}", statpath);
}

// don't get confused by the name pls
MODFUNC(disk_fsname)
{
    mount_buf_t buf;
    return Ok(TRY_GET(get_disk_info(cb_info, buf)).mnt_type);
}

MODFUNC(disk_device)
{
    mount_buf_t buf;
    return Ok(TRY_GET(get_disk_info(cb_info, buf)).mnt_fsname);
}

MODFUNC(disk_mountdir)
{
    mount_buf_t buf;
    return Ok(TRY_GET(get_disk_info(cb_info, buf)).mnt_dir);
}

MODFUNC(disk_types)
{
    mount_buf_t                    buf;
    const mntent&                  device = TRY_GET(get_disk_info(cb_info, buf));
    const GeneralContext<DiskType> types  = get_disk_type(&device);
    std::string                    str;
    if (types.Has(DiskType::External))
        str += "External, ";
    if (types.Has(DiskType::Hidden))
        str += "Hidden, ";
    if (types.Has(DiskType::ReadOnly))
        str += "Read-only, ";

    if (!str.empty())
        str.erase(str.length() - 2);

    return Ok(str);
}

MODFUNC(auto_disk)
{
    const auto& mounts = open_mounts();
    if (!mounts)
        return Err("/proc/mounts couldn't be read");

    eval_state_t&      state     = cb_info->state;
    const bool         hide_line = state.line.hidden;
    bool               any_disk  = false;
    std::vector<dev_t> shown;
    mount_buf_t        buf;
    mntent             entry;
    while (const mntent* device = getmntent_r(mounts.get(), &entry, buf.data(), sizeof(buf)))
    {
        if (!is_physical_device(device))
            continue;

        if (!g_config->auto_disks_types.Intersects(get_disk_type(device)))
            continue;

        // A bind mount has the st_dev of the filesystem it shows, a btrfs subvolume its own
        struct stat mount_stat;
        if (!g_config->auto_disks_show_dupl && stat(device->mnt_dir, &mount_stat) == 0)
        {
            if (std::ranges::find(shown, mount_stat.st_dev) != shown.end())
                continue;
            shown.push_back(mount_stat.st_dev);
        }

        debug("AUTO: device->mnt_dir = {} && device->mnt_fsname = {}", device->mnt_dir, device->mnt_fsname);
        any_disk          = true;
        state.line.hidden = false;
        std::string line  = parse(format_auto_query_string(g_config->auto_disks_fmt, device), state);
        // a failed module drops only its own disk
        if (!state.line.hidden)
            state.line.extra_lines.push_back(std::move(line));
    }
    // the disks replace the line, so it goes if they all failed
    state.line.hidden = hide_line || (any_disk && state.line.extra_lines.empty());
    return Ok("");
}

MODFUNC2(double, disk_total)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    // unsigned long overflows on 32-bit
    return Ok(static_cast<double>(fs.f_blocks) * static_cast<double>(fs.f_frsize));
}

MODFUNC2(double, disk_free)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_bfree) * static_cast<double>(fs.f_frsize));
}

MODFUNC2(double, disk_avail)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    // Unlike f_bfree, without the blocks reserved for root
    return Ok(static_cast<double>(fs.f_bavail) * static_cast<double>(fs.f_frsize));
}

MODFUNC2(double, disk_used)
{
    struct statvfs fs;
    TRY(get_disk_usage_info(cb_info, &fs));

    return Ok(static_cast<double>(fs.f_blocks - fs.f_bfree) * static_cast<double>(fs.f_frsize));
}
