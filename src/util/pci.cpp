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

#include "util/pci.hpp"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "pci.ids.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"

// A file's text, mapped so that only the pages read are loaded. Empty if it can't be
class MappedFile
{
public:
    explicit MappedFile(const std::string& path)
    {
        const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0)
        {
            debug("can't open '{}'", path);
            return;
        }

        struct stat st;
        if (fstat(fd, &st) == 0 && st.st_size > 0)
        {
            const auto size = static_cast<size_t>(st.st_size);
            void*      data = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (data != MAP_FAILED)
                m_text = { static_cast<const char*>(data), size };
        }
        close(fd);
    }

    ~MappedFile()
    {
        if (!m_text.empty())
            munmap(const_cast<char*>(m_text.data()), m_text.size());
    }

    MappedFile(const MappedFile&)            = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    [[nodiscard]] std::string_view GetText() const { return m_text; }

private:
    std::string_view m_text;
};

// Take the first line off `text`
static std::string_view next_line(std::string_view& text)
{
    const std::string_view line = text.substr(0, text.find('\n'));
    text.remove_prefix(std::min(line.size() + 1, text.size()));
    return line;
}

static std::optional<std::uint16_t> parse_id(const std::string_view id)
{
    return str_to_num<std::uint16_t>(id.starts_with("0x") ? id.substr(2) : id, NumBase::Hex);
}

static std::string find_name(const std::span<const pci_entry_t> entries, const std::uint32_t id)
{
    const auto it = std::ranges::lower_bound(entries, id, {}, &pci_entry_t::id);
    if (it == entries.end() || it->id != id)
        return UNKNOWN;

    return &pci_names[it->name];
}

std::string bs_pci_array(const std::string_view vendor_id_s, const std::string_view pci_id_s)
{
    const std::optional<std::uint16_t> vendor_id = parse_id(vendor_id_s);
    const std::optional<std::uint16_t> pci_id    = parse_id(pci_id_s);
    if (!vendor_id || !pci_id)
        return UNKNOWN;

    return find_name(pci_devices, static_cast<std::uint32_t>(*vendor_id) << 16 | *pci_id);
}

std::string bs_pci_array(const std::string_view vendor_id_s)
{
    const std::optional<std::uint16_t> vendor_id = parse_id(vendor_id_s);
    return vendor_id ? find_name(pci_vendors, *vendor_id) : UNKNOWN;
}

static std::optional<std::string> find_in_pci_ids(std::string_view                   text,
                                                  const std::uint16_t                vendor_id,
                                                  const std::optional<std::uint16_t> pci_id)
{
    const std::string& vendor_start = fmt::format("{:04x}  ", vendor_id);
    if (!text.starts_with(vendor_start))
    {
        const size_t pos = text.find('\n' + vendor_start);
        if (pos == std::string_view::npos)
            return std::nullopt;
        text.remove_prefix(pos + 1);
    }

    std::string name(next_line(text).substr(vendor_start.size()));
    if (pci_id)
    {
        // Subdevices have two tabs
        const std::string& device_start = fmt::format("\t{:04x}  ", *pci_id);
        std::string_view   line;
        while (!line.starts_with(device_start))
        {
            if (text.empty())
                return std::nullopt;

            line                   = next_line(text);
            const bool next_vendor = !line.empty() && line[0] != '\t' && line[0] != '#';
            if (next_vendor)
                return std::nullopt;
        }
        name = line.substr(device_start.size());
    }

    strip(name);
    return name;
}

std::optional<std::string> search_pci_ids(const std::vector<std::string>& files,
                                          const std::string_view          vendor_id_s,
                                          const std::string_view          pci_id_s)
{
    const std::optional<std::uint16_t> vendor_id = parse_id(vendor_id_s);
    const std::optional<std::uint16_t> pci_id    = parse_id(pci_id_s);
    if (!vendor_id || (!pci_id && !pci_id_s.empty()))
        return std::nullopt;

    for (const std::string& path : files)
    {
        const MappedFile file(expand_var(path));
        if (std::optional<std::string> name = find_in_pci_ids(file.GetText(), *vendor_id, pci_id))
        {
            debug("'{}' is from '{}'", *name, path);
            return name;
        }
    }

    return std::nullopt;
}

std::optional<std::string> search_amdgpu_ids(const std::vector<std::string>& files,
                                             const std::string_view          pci_id_s,
                                             const std::string_view          revision_s)
{
    const std::optional<std::uint16_t> pci_id   = parse_id(pci_id_s);
    const std::optional<std::uint16_t> revision = parse_id(revision_s);
    if (!pci_id || !revision)
        return std::nullopt;

    // 7340,	C5,	AMD Radeon RX 5500 XT
    const std::string& line_start = fmt::format("{:04X},", *pci_id);
    for (const std::string& path : files)
    {
        const MappedFile file(expand_var(path));
        std::string_view text = file.GetText();
        while (!text.empty())
        {
            const std::string_view line = next_line(text);
            if (!line.starts_with(line_start))
                continue;

            const size_t name_comma = line.find(',', line_start.size());
            if (name_comma == std::string_view::npos)
                continue;

            std::string line_revision(line.substr(line_start.size(), name_comma - line_start.size()));
            strip(line_revision);
            if (parse_id(line_revision) != revision)
                continue;

            std::string name(line.substr(name_comma + 1));
            strip(name);
            debug("'{}' is from '{}'", name, path);
            return name;
        }
    }

    return std::nullopt;
}
