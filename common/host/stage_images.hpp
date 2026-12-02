// Every stage's code from the player's disc, as the game has it when it runs:
// scripts/stage-images.py in C++, so the device can recompile the stages
// itself. Each stage PRX gives two images: as loaded (its own relocations,
// only module_start runs from it) and as linked to the engine with the
// stage's .rlc file from its _zar archive.
//
// The images, their hashes and the module_start closure are byte for byte
// what the script writes (mod<BASE>_mgp_stage_<HASH>.bin, .entry, .startup).
#pragma once

#include "kernel/iso_image.hpp"
#include "psprecomp/deflate.hpp"
#include "psprecomp/guest_memory.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mgs::stages {

// Where the port loads the engine (text, data) and the stages.
struct Layout {
    std::uint32_t engine_text;
    std::uint32_t engine_data;
    std::uint32_t stage_base;
};

struct StageImage {
    std::string stage;   // the folder name on the disc
    bool linked{};       // linked to the engine, or as loaded
    std::vector<std::uint8_t> code;
    std::uint64_t hash{}; // FNV-1a of code: the image's identity
    std::uint32_t entry{}; // module_start
    // module_start's static closure (byte ranges) when only that runs from
    // the image; empty for a full corpus.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> startup;

    // mod<BASE>_mgp_stage_<HASH>, as the module dumps and corpora are named.
    [[nodiscard]] std::string module_name(std::uint32_t stage_base) const {
        char name[64];
        std::snprintf(name, sizeof name, "mod%08X_mgp_stage_%016llX", stage_base, static_cast<unsigned long long>(hash));
        return name;
    }
};

namespace detail {

inline std::uint64_t fnv1a64(std::span<const std::uint8_t> data) {
    std::uint64_t value = 0xCBF29CE484222325ull;
    for (const std::uint8_t byte : data) value = (value ^ byte) * 0x100000001B3ull;
    return value;
}

inline std::uint32_t load32(std::span<const std::uint8_t> data, std::size_t at) {
    if (at + 4u > data.size()) throw std::runtime_error("stage image: read past the end");
    std::uint32_t value;
    std::memcpy(&value, data.data() + at, 4);
    return value;
}

inline std::uint16_t load16(std::span<const std::uint8_t> data, std::size_t at) {
    if (at + 2u > data.size()) throw std::runtime_error("stage image: read past the end");
    std::uint16_t value;
    std::memcpy(&value, data.data() + at, 2);
    return value;
}

inline void store32(std::vector<std::uint8_t> &data, std::size_t at, std::uint32_t value) {
    if (at + 4u > data.size()) throw std::runtime_error("stage image: write past the end");
    std::memcpy(data.data() + at, &value, 4);
}

using Relocation = std::pair<std::uint32_t, std::uint32_t>; // offset, info

inline std::vector<Relocation> relocations(std::span<const std::uint8_t> data) {
    std::vector<Relocation> out;
    for (std::size_t at = 0; at + 8u <= data.size(); at += 8u) out.emplace_back(load32(data, at), load32(data, at + 4u));
    return out;
}

inline std::uint32_t high_half(std::uint32_t value) {
    const std::uint32_t low = value & 0xFFFFu;
    const std::uint32_t signed_low = (low & 0x8000u) ? low - 0x10000u : low;
    return ((value - signed_low) >> 16u) & 0xFFFFu;
}

// PSP relocation entries applied to `memory`, which holds the image from
// patch_bases[0]. A PRX's own HI16 pairs with the next LO16 of the same
// segments; the engine's loader pairs it with the next LO16 of any and reads
// that low half at the HI16's segment.
inline void relocate(std::vector<std::uint8_t> &memory, const std::vector<Relocation> &entries,
                     const std::vector<std::uint32_t> &patch_bases, const std::vector<std::uint32_t> &target_bases,
                     bool engine) {
    const std::vector<std::uint8_t> snapshot = engine ? std::vector<std::uint8_t>{} : memory;
    const auto original = [&]() -> std::span<const std::uint8_t> { return engine ? memory : snapshot; };
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto [offset, info] = entries[i];
        const std::uint32_t kind = info & 0xFFu, segment = (info >> 8u) & 0xFFu;
        const std::uint32_t target = (info >> 16u) & 0xFFu;
        if (segment >= patch_bases.size() || target >= target_bases.size())
            throw std::runtime_error("stage image: relocation names a missing segment");
        const std::size_t where = patch_bases[segment] - patch_bases[0] + offset;
        const std::uint32_t base = target_bases[target];
        std::uint32_t op = load32(original(), where);
        if (kind == 2u) {
            op += base;
        } else if (kind == 4u) {
            op = (op & 0xFC000000u) | (((op & 0x3FFFFFFu) + (base >> 2u)) & 0x3FFFFFFu);
        } else if (kind == 5u) {
            std::optional<std::size_t> pair;
            for (std::size_t j = i + 1u; j < entries.size(); ++j) {
                if ((entries[j].second & 0xFFu) == 6u && (engine || entries[j].second >> 8u == info >> 8u)) {
                    pair = j;
                    break;
                }
            }
            if (!pair && !engine) continue;
            const std::uint32_t low_segment = engine ? segment : (entries[*pair].second >> 8u) & 0xFFu;
            if (low_segment >= patch_bases.size())
                throw std::runtime_error("stage image: relocation names a missing segment");
            const std::size_t low_at =
                patch_bases[low_segment] - patch_bases[0] + entries[pair ? *pair : i].first;
            const std::uint32_t low = load32(original(), low_at) & 0xFFFFu;
            const std::uint32_t signed_low = (low & 0x8000u) ? low - 0x10000u : low;
            op = (op & 0xFFFF0000u) | high_half(((op & 0xFFFFu) << 16u) + signed_low + base);
        } else if (kind == 6u) {
            op = (op & 0xFFFF0000u) | ((op + base) & 0xFFFFu);
        } else {
            continue;
        }
        store32(memory, where, op);
    }
}

// The stage code after PRX relocation, optionally linked to the engine.
inline std::vector<std::uint8_t> stage_code(std::span<const std::uint8_t> prx, std::span<const std::uint8_t> rlc,
                                            const Layout &layout, bool linked) {
    const std::uint32_t shoff = load32(prx, 0x20u), phoff = load32(prx, 0x1Cu);
    const std::uint16_t phnum = load16(prx, 0x2Cu), shnum = load16(prx, 0x30u), shstrndx = load16(prx, 0x32u);
    struct Segment { std::uint32_t type, offset, vaddr, filesz, memsz; };
    std::vector<Segment> loads;
    for (std::uint32_t i = 0; i < phnum; ++i) {
        const std::size_t at = phoff + i * 32u;
        if (load32(prx, at) == 1u)
            loads.push_back({1u, load32(prx, at + 4u), load32(prx, at + 8u), load32(prx, at + 16u), load32(prx, at + 20u)});
    }
    if (loads.empty()) throw std::runtime_error("stage image: the PRX has no loadable segment");
    std::vector<std::uint32_t> bases;
    std::uint32_t size = 0u;
    for (const Segment &segment : loads) {
        bases.push_back(layout.stage_base + segment.vaddr);
        size = std::max(size, segment.vaddr + segment.memsz);
    }
    std::vector<std::uint8_t> memory(size);
    for (const Segment &segment : loads) {
        if (segment.offset + segment.filesz > prx.size() || segment.vaddr + segment.filesz > memory.size())
            throw std::runtime_error("stage image: segment outside the PRX");
        std::memcpy(memory.data() + segment.vaddr, prx.data() + segment.offset, segment.filesz);
    }
    struct Section { std::uint32_t name, type, addr, offset, size; };
    std::vector<Section> sections;
    for (std::uint32_t i = 0; i < shnum; ++i) {
        const std::size_t at = shoff + i * 40u;
        sections.push_back({load32(prx, at), load32(prx, at + 4u), load32(prx, at + 12u), load32(prx, at + 16u),
                            load32(prx, at + 20u)});
    }
    if (shstrndx >= sections.size()) throw std::runtime_error("stage image: no section names");
    const std::uint32_t names = sections[shstrndx].offset;
    const auto section_name = [&](const Section &section) {
        std::string name;
        for (std::size_t at = names + section.name; at < prx.size() && prx[at] != 0u; ++at)
            name += static_cast<char>(prx[at]);
        return name;
    };
    for (const Section &section : sections) {
        if (section.type != 0x700000A0u) continue;
        if (section.offset + section.size > prx.size()) throw std::runtime_error("stage image: relocations outside the PRX");
        relocate(memory, relocations(prx.subspan(section.offset, section.size)), bases, bases, false);
    }
    if (linked) {
        relocate(memory, relocations(rlc.first(rlc.size() & ~std::size_t{7})), bases,
                 {layout.engine_text, layout.engine_data}, true);
    }
    // The port's code: the first segment, up to the import stubs.
    std::uint32_t end = loads[0].memsz;
    for (const Section &section : sections)
        if (section_name(section) == ".sceStub.text") end = std::min(end, section.addr);
    memory.resize(std::min<std::size_t>(end, memory.size()));
    return memory;
}

// module_start's static closure in a startup image, as byte ranges, or none
// when it has computed jumps or calls or leaves the image.
inline std::optional<std::vector<std::pair<std::uint32_t, std::uint32_t>>>
startup_ranges(std::span<const std::uint8_t> code, std::uint32_t base, std::uint32_t entry) {
    std::set<std::uint32_t> seen, walked;
    std::vector<std::int64_t> work{static_cast<std::int64_t>(entry) - base};
    while (!work.empty()) {
        std::int64_t at = work.back();
        work.pop_back();
        while (!walked.contains(static_cast<std::uint32_t>(at))) {
            if (at < 0 || at > static_cast<std::int64_t>(code.size()) - 8) return std::nullopt;
            const std::uint32_t word = load32(code, static_cast<std::size_t>(at));
            seen.insert(static_cast<std::uint32_t>(at));
            walked.insert(static_cast<std::uint32_t>(at));
            const std::uint32_t op = word >> 26u, rs = (word >> 21u) & 31u, rt = (word >> 16u) & 31u;
            const std::int64_t branch = at + 4 + static_cast<std::int64_t>(static_cast<std::int16_t>(word & 0xFFFFu)) * 4;
            const std::int64_t jump = static_cast<std::int64_t>(((base + static_cast<std::uint32_t>(at) + 4u) & 0xF0000000u) |
                                                                ((word & 0x3FFFFFFu) << 2u)) - base;
            if (op == 0u && ((word & 0x3Fu) == 8u || (word & 0x3Fu) == 9u)) { // jr, jalr
                if ((word & 0x3Fu) == 9u || rs != 31u) return std::nullopt;
                seen.insert(static_cast<std::uint32_t>(at + 4));
                break;
            }
            if (op == 2u || op == 3u || (op == 4u && rs == 0u && rt == 0u)) { // j, jal, b
                seen.insert(static_cast<std::uint32_t>(at + 4));
                const std::int64_t target = (op == 2u || op == 3u) ? jump : branch;
                if (op == 3u) {
                    work.push_back(target);
                    at += 8;
                } else {
                    at = target;
                }
                continue;
            }
            const bool conditional = op == 4u || op == 5u || op == 6u || op == 7u || op == 0x14u || op == 0x15u ||
                op == 0x16u || op == 0x17u ||
                (op == 1u && (rt <= 3u || (rt >= 16u && rt <= 19u))) || ((op == 0x11u || op == 0x12u) && rs == 8u);
            if (conditional) { // conditional branches and calls, FPU and VFPU too
                seen.insert(static_cast<std::uint32_t>(at + 4));
                work.push_back(branch);
                at += 8;
                continue;
            }
            at += 4;
        }
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> ranges;
    for (const std::uint32_t at : seen) {
        if (!ranges.empty() && ranges.back().second == at) ranges.back().second = at + 4u;
        else ranges.emplace_back(at, at + 4u);
    }
    return ranges;
}

// The files of a stage's _zar archive: zlib over a list of name, size, data.
inline std::map<std::string, std::vector<std::uint8_t>> zar_files(std::span<const std::uint8_t> zar) {
    // A zlib stream: two header bytes, raw DEFLATE, an Adler-32 trailer.
    if (zar.size() < 4u + 2u) throw std::runtime_error("stage image: _zar too short");
    constexpr std::uint32_t kInput = 0x08000000u;
    const std::uint32_t input_size = static_cast<std::uint32_t>(zar.size() - 4u - 2u);
    // The inflater works on guest memory, which comes in 32 or 64 MiB.
    constexpr std::uint32_t kMemory = 64u * 1024u * 1024u;
    const std::uint32_t output = kInput + ((input_size + 0xFFFu) & ~0xFFFu);
    if (output - kInput >= kMemory / 2u) throw std::runtime_error("stage image: _zar too large");
    const std::uint32_t capacity = kMemory - (output - kInput);
    psprecomp::GuestMemory memory(kMemory);
    memory.copy_in(kInput, zar.subspan(6u));
    const auto result = psprecomp::inflate_raw_deflate(memory, output, capacity, kInput);
    if (result.status != psprecomp::RawDeflateStatus::Ok) throw std::runtime_error("stage image: _zar is not zlib");
    std::vector<std::uint8_t> data(result.output_size);
    memory.copy_out(output, data);

    std::map<std::string, std::vector<std::uint8_t>> files;
    std::size_t position = 4u;
    while (position < data.size()) {
        const auto end = std::find(data.begin() + static_cast<std::ptrdiff_t>(position), data.end(), std::uint8_t{0});
        if (end == data.end()) break;
        std::string name(data.begin() + static_cast<std::ptrdiff_t>(position), end);
        if (name.empty()) break;
        position = ((static_cast<std::size_t>(end - data.begin()) + 1u + 3u) & ~std::size_t{3});
        const std::uint32_t size = load32(data, position);
        position = (position + 1u + 15u) & ~std::size_t{15};
        if (position + size > data.size()) throw std::runtime_error("stage image: _zar entry past the end");
        files[name].assign(data.begin() + static_cast<std::ptrdiff_t>(position),
                           data.begin() + static_cast<std::ptrdiff_t>(position + size));
        position += size + 1u;
    }
    return files;
}

inline std::vector<std::uint8_t> read_file(portablekit::IsoImage &iso, const std::string &path) {
    const auto entry = iso.find(path);
    if (!entry || entry->directory) throw std::runtime_error("not on the disc: " + path);
    std::vector<std::uint8_t> data(entry->size);
    if (iso.read(static_cast<std::uint64_t>(entry->lba) * portablekit::IsoImage::kSectorSize, data) != data.size())
        throw std::runtime_error("cannot read " + path);
    return data;
}

} // namespace detail

// The stage folders on the disc, sorted as the script sorts them.
inline std::vector<std::string> stage_names(portablekit::IsoImage &iso) {
    std::vector<std::string> stages;
    for (const std::string &name : iso.list("PSP_GAME/USRDIR/STAGE")) {
        std::string lower = name;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return std::tolower(c); });
        if (iso.find("PSP_GAME/USRDIR/STAGE/" + name + "/" + name + ".PRX") ||
            iso.find("PSP_GAME/USRDIR/STAGE/" + name + "/" + lower + ".prx"))
            stages.push_back(lower);
    }
    std::sort(stages.begin(), stages.end());
    return stages;
}

// Both images of one stage: as loaded, then linked.
inline std::vector<StageImage> stage_images(portablekit::IsoImage &iso, const std::string &stage, const Layout &layout) {
    const std::string folder = "PSP_GAME/USRDIR/STAGE/" + stage + "/";
    const std::vector<std::uint8_t> prx = detail::read_file(iso, folder + stage + ".prx");
    const auto archive = detail::zar_files(detail::read_file(iso, folder + "_zar"));
    const auto rlc_it = archive.find(stage + ".rlc");
    const std::vector<std::uint8_t> rlc = rlc_it != archive.end() ? rlc_it->second : std::vector<std::uint8_t>{};
    std::vector<StageImage> images;
    for (const bool linked : {false, true}) {
        StageImage image;
        image.stage = stage;
        image.linked = linked;
        image.code = detail::stage_code(prx, rlc, layout, linked);
        image.hash = detail::fnv1a64(image.code);
        // module_start need not have a prologue the analyzer recognises.
        image.entry = layout.stage_base + detail::load32(prx, 0x18u);
        if (!linked) {
            if (auto ranges = detail::startup_ranges(image.code, layout.stage_base, image.entry)) image.startup = *ranges;
        }
        images.push_back(std::move(image));
    }
    return images;
}

} // namespace mgs::stages
