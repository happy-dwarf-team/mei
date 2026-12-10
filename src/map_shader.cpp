#include "map_shader.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <format>
#include <list>
#include <mutex>
#include <optional>
#include <string_view>

#include <anvil/anvil.hpp>

#include "map_field.hpp"

namespace unicode_patch {

namespace {

constexpr const char* kShader = "gfx/FX/mapname.shader";
// How PhysFS names Mei's archive.
constexpr const char* kArchive = "mei-map-names.zip";
// The game's file is 3 KB.
constexpr std::int64_t kMostBytes = 1 << 20;

// PhysFS as eu4.exe exports it.
struct PhysFs {
    void* (*open_read)(const char*) = nullptr;
    std::int64_t (*file_length)(void*) = nullptr;
    std::int64_t (*read_bytes)(void*, void*, std::uint64_t) = nullptr;
    int (*close)(void*) = nullptr;
    const char* (*real_dir)(const char*) = nullptr;
    int (*mount_memory)(const void*, std::uint64_t, void (*)(void*), const char*, const char*, int) = nullptr;

    bool load() noexcept {
        const auto game = GetModuleHandleW(nullptr);
        const auto get = [&](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(GetProcAddress(game, name));
            return function != nullptr;
        };
        return get(open_read, "PHYSFS_openRead") && get(file_length, "PHYSFS_fileLength") &&
               get(read_bytes, "PHYSFS_readBytes") && get(close, "PHYSFS_close") &&
               get(real_dir, "PHYSFS_getRealDir") && get(mount_memory, "PHYSFS_mountMemory");
    }

    std::optional<std::string> read(const char* path) const {
        const auto file = open_read(path);
        if (!file) return std::nullopt;
        std::optional<std::string> data;
        if (const auto length = file_length(file); length >= 0 && length <= kMostBytes) {
            data.emplace(static_cast<std::size_t>(length), '\0');
            if (read_bytes(file, data->data(), static_cast<std::uint64_t>(length)) != length) data.reset();
        }
        close(file);
        return data;
    }

    bool mounted() const {
        const auto dir = real_dir(kShader);
        return dir && std::string_view(dir) == kArchive;
    }
};

std::mutex g_mutex;
PhysFs g_physfs;
bool g_found = false, g_asked = false, g_fields = false;
// What PhysFS reads from: it keeps no copy, so an archive stays for the process.
std::list<std::string> g_archives;
std::string g_why;

bool mount() {
    if (!g_found && !(g_found = g_physfs.load())) {
        g_why = "the game exports no PhysFS functions";
        return false;
    }
    if (g_physfs.mounted()) return true;
    const auto text = g_physfs.read(kShader);
    if (!text) {
        g_why = std::format("{} was not read", kShader);
        return false;
    }
    auto changed = field_shader(*text, kFieldSpread);
    if (!changed) {
        const auto dir = g_physfs.real_dir(kShader);
        g_why = std::format("{} of {} does not read the page as the game's does", kShader, dir ? dir : "?");
        return false;
    }
    const auto& archive = g_archives.emplace_back(stored_zip(kShader, *changed));
    if (!g_physfs.mount_memory(archive.data(), archive.size(), nullptr, kArchive, nullptr, 0)) {
        g_why = "PhysFS did not mount the changed shader";
        return false;
    }
    if (!g_physfs.mounted()) {
        g_why = "the game finds another shader first";
        return false;
    }
    return true;
}

}  // namespace

bool map_names_from_fields() noexcept {
    try {
        std::lock_guard lock(g_mutex);
        g_asked = true;
        g_fields = mount();
        if (!g_fields) anvil::Host{}.warn("map names stay plain glyphs: {}", g_why);
        return g_fields;
    } catch (...) {
        return false;
    }
}

std::string map_shader_summary() {
    std::lock_guard lock(g_mutex);
    if (!g_asked) return {};
    if (!g_fields) return std::format("map names: plain glyphs ({})", g_why);
    return std::format("map names: drawn from distance fields{}",
                       g_physfs.mounted() ? "" : ", but the game no longer finds Mei's shader");
}

}  // namespace unicode_patch
