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

#ifndef _UTIL_CONTEXT_HPP_
#define _UTIL_CONTEXT_HPP_

// Flags indexed by an enum class, from oshot

#include <array>
#include <bitset>
#include <cstddef>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

// ------------------------------
// Template functions
// ------------------------------

/**
 * Convert an enum class value to its index, for arrays and bitsets sized by the enum's COUNT
 * @param e The enum value
 **/
template <typename E>
constexpr size_t idx(E e) noexcept
{
    static_assert(std::is_enum_v<E>);
    return static_cast<size_t>(e);
}

/**
 * Convert an index back to an enum class value. The opposite of idx()
 * @param n The index
 **/
template <typename E, typename T>
constexpr E toe(T n) noexcept
{
    static_assert(std::is_integral_v<T>);
    return static_cast<E>(n);
}

// ------------------------------
// Classes
// ------------------------------

// Flags indexed by an enum class that ends with COUNT
template <typename Enum>
struct GeneralContext
{
    // One bit per enum value
    std::bitset<idx(Enum::COUNT)> flags;

    // Whether any of `e` is set
    template <typename... E>
    [[nodiscard]] bool HasAny(E... e) const
    {
        return (Has(e) || ...);
    }

    // Set the flag, or clear it if `flag` is false
    void Set(Enum e, bool flag = true) { flags.set(idx(e), flag); }

    // Clear the flag
    void Clear(Enum e) { flags.reset(idx(e)); }

    // Flip the flag
    void Toggle(Enum e) { flags.flip(idx(e)); }

    // Whether the flag is set
    [[nodiscard]] bool Has(Enum e) const { return flags.test(idx(e)); }

    // Whether a flag is set in both
    [[nodiscard]] bool Intersects(const GeneralContext& other) const { return (flags & other.flags).any(); }

    // Clears the flag, returning whether it was set
    bool Take(Enum e)
    {
        const bool was = Has(e);
        Clear(e);
        return was;
    }

    bool operator==(const GeneralContext&) const = default;
};

// GeneralContext whose flags have names, as a config file lists them. `Names[idx(e)]` is e's
template <typename Enum, const std::array<std::string_view, idx(Enum::COUNT)>& Names>
struct NamedContext : public GeneralContext<Enum>
{
    NamedContext() = default;

    // Only the flags `e` set
    template <typename... E>
    explicit NamedContext(E... e)
    {
        (this->Set(e), ...);
    }

    // The names of the flags that are set, in the enum's order
    [[nodiscard]] std::vector<std::string> SetNames() const
    {
        std::vector<std::string> ret;
        for (size_t i = 0; i < Names.size(); ++i)
            if (this->flags.test(i))
                ret.emplace_back(Names[i]);
        return ret;
    }
};

#endif  // _UTIL_CONTEXT_HPP_
