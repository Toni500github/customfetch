#include <array>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

#include "core_modules.hh"
#include "libcufetch/common.hh"
#include "switch_fnv1a.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

static Result<std::string> read_value(const std::string_view name)
{
    if (!g_os_release)
        return Err("/etc/os-release couldn't be opened");

    if (fseek(g_os_release, 0, SEEK_SET) != 0)
        return Err("/etc/os-release couldn't be rewound");

    std::optional<std::string> result;
    char*                      line = nullptr;
    size_t                     len  = 0;

    while (getline(&line, &len, g_os_release) != -1)
    {
        if (name.length() > len || strncmp(line, name.data(), name.length()) != 0)
            continue;

        char* start = strchr(line + name.length(), '"'); /* Get first occurence of " */
        if (start)
            start++; /* Get after the " */
        else
            start = line + name.length(); /* No ", get the start. */

        char* end = strrchr(start, '"'); /* Get last occurence of " */
        if (!end)
            end = line + strlen(line) - 1; /* Set to the end of the string -- no newline. */

        result.emplace(start, end - start);
        break;
    }

    free(line);
    if (!result)
        return Err("no {} in /etc/os-release", name);

    return Ok(*result);
}

MODFUNC2(unsigned long, os_uptime)
{
    const std::string& buf = read_by_syspath("/proc/uptime");
    if (buf != UNKNOWN)
        return Ok(std::strtoul(buf.c_str(), nullptr, 10));  // 19065.18 190952.06

    struct std::timespec uptime;
    if (clock_gettime(CLOCK_BOOTTIME, &uptime) != 0)
        return Err("clock_gettime() failed: {}", std::strerror(errno));

    return Ok(static_cast<unsigned long>(uptime.tv_sec));
}

MODFUNC(os_name)
{
    return read_value("NAME=");
}

MODFUNC(os_pretty_name)
{
    return read_value("PRETTY_NAME=");
}

MODFUNC(os_name_id)
{
    return read_value("ID=");
}

MODFUNC(os_version_id)
{
    return read_value("VERSION_ID=");
}

MODFUNC(os_version_codename)
{
    return read_value("VERSION_CODENAME=");
}

MODFUNC(os_kernel_name)
{
    return Ok(g_core_state.uname.sysname);
}

MODFUNC(os_kernel_version)
{
    return Ok(g_core_state.uname.release);
}

MODFUNC(os_hostname)
{
    return Ok(g_core_state.uname.nodename);
}

MODFUNC(os_initsys_name)
{
    // there's no way PID 1 doesn't exist.
    // But /proc can hide it from other users (hidepid)
    std::ifstream f_initsys("/proc/1/comm", std::ios::binary);
    if (!f_initsys.is_open())
        return Err("/proc/1/comm couldn't be opened");

    std::string initsys;
    std::getline(f_initsys, initsys);

    if (const size_t pos = initsys.find('\0'); pos != std::string::npos)
        initsys.erase(pos);

    if (const size_t pos = initsys.rfind('/'); pos != std::string::npos)
        initsys.erase(0, pos + 1);

    return Ok(initsys);
}

MODFUNC(os_initsys_version)
{
    std::string                os_initsys_version;
    std::string                path;
    std::array<char, PATH_MAX> buf;
    if (realpath(which("init").c_str(), buf.data()))
        path = buf.data();

    std::ifstream f(path, std::ios::in);
    std::string   line;

    const std::string& name = str_tolower(TRY_GET(os_initsys_name(nullptr)));
    switch (fnv1a32::hash(name))
    {
        case "systemd"_fnv1a32:
        case "systemctl"_fnv1a32:
        {
            while (read_binary_file(f, line))
            {
                if (line.ends_with("running in %ssystem mode (%s)"))
                {
                    os_initsys_version = line.substr("systemd "_len);
                    const size_t pos   = os_initsys_version.find(' ');
                    if (pos != std::string::npos)
                        os_initsys_version.erase(pos);
                    break;
                }
            }
        }
        break;
        case "openrc"_fnv1a32:
        {
            std::string tmp;
            while (read_binary_file(f, line))
            {
                if (line == "RC_VERSION")
                {
                    os_initsys_version = tmp;
                    break;
                }
                tmp = line;
            }
        }
        break;
        default: break;
    }

    if (os_initsys_version.empty())
        return Err("no version found in the {} binary", name);

    return Ok(os_initsys_version);
}
