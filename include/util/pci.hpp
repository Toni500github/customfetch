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

#ifndef _UTIL_PCI_HPP_
#define _UTIL_PCI_HPP_

// PCI vendor and device names, from the table in pci.ids.hpp or files like it

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "libcufetch/common.hh"

/**
 * Get the name of a device, with a binary search in the PCI table
 * @param vendor_id_s The vendor ID, with or without "0x" (e.g. 10de)
 * @param pci_id_s The device ID, with or without "0x" (e.g. 1f82)
 * @return The device name, else UNKNOWN (e.g. TU117 [GeForce GTX 1650])
 **/
EXPORT std::string bs_pci_array(const std::string_view vendor_id_s, const std::string_view pci_id_s);

/**
 * Get the name of a vendor, with a binary search in the PCI table
 * @param vendor_id_s The vendor ID, with or without "0x" (e.g. 10de)
 * @return The vendor name, else UNKNOWN
 **/
EXPORT std::string bs_pci_array(const std::string_view vendor_id_s);

/**
 * Get the name of a device or vendor from pci.ids files
 * @param files The files to search, first to last, passed through expand_var(). One that can't be read is skipped
 * @param vendor_id_s The vendor ID, with or without "0x" (e.g. 10de)
 * @param pci_id_s The device ID, with or without "0x" (e.g. 1f82), or empty for the vendor's name
 * @return The name in the first file that has it
 **/
EXPORT std::optional<std::string> search_pci_ids(const std::vector<std::string>& files,
                                                 const std::string_view          vendor_id_s,
                                                 const std::string_view          pci_id_s = {});

/**
 * Get the name of an AMD GPU from libdrm's amdgpu.ids files, which tell apart the cards that share a device ID
 * @param files The files to search, first to last, passed through expand_var(). One that can't be read is skipped
 * @param pci_id_s The device ID, with or without "0x" (e.g. 7340)
 * @param revision_s The PCI revision, with or without "0x" (e.g. c5)
 * @return The name in the first file that has it (e.g. AMD Radeon RX 5500 XT)
 **/
EXPORT std::optional<std::string> search_amdgpu_ids(const std::vector<std::string>& files,
                                                    const std::string_view          pci_id_s,
                                                    const std::string_view          revision_s);

#endif  // _UTIL_PCI_HPP_
