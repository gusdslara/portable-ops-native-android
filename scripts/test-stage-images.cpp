// Checks common/host/stage_images.hpp against scripts/stage-images.py: given
// a local PO ULUS-10202 disc image and a folder the script wrote,
//   test-stage-images PO.iso SCRIPT_OUTPUT
// requires every image, .entry and .startup to be the same, byte for byte.
// Build (from the repository root, after a desktop build in out/po):
//   c++ -std=c++20 -O2 -Iportablekit/include -Iportablekit/host -Icommon/host \
//       scripts/test-stage-images.cpp portablekit/host/kernel/iso_image.cpp \
//       portablekit/src/deflate.cpp portablekit/src/guest_memory.cpp -o out/test-stage-images
#include "stage_images.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

namespace {

std::string read_text(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) {
        std::cerr << "usage: test-stage-images PO.iso SCRIPT_OUTPUT\n";
        return 2;
    }
    // PO NA 1.02 (scripts/stage-images.py EDITIONS['po']).
    const mgs::stages::Layout layout{0x08804000u, 0x08804000u + 0x1EED40u, 0x08B72F00u};
    portablekit::IsoImage iso(argv[1]);
    const std::filesystem::path expected = argv[2];
    std::size_t images = 0u, failures = 0u;
    for (const std::string &stage : mgs::stages::stage_names(iso)) {
        for (const auto &image : mgs::stages::stage_images(iso, stage, layout)) {
            ++images;
            const std::filesystem::path base = expected / image.module_name(layout.stage_base);
            const std::string code(image.code.begin(), image.code.end());
            char entry[16];
            std::snprintf(entry, sizeof entry, "0x%08X\n", image.entry);
            std::ostringstream startup;
            for (const auto &[from, to] : image.startup) startup << std::hex << std::uppercase << from << '-' << to << '\n';
            const bool startup_ok = image.startup.empty()
                ? !std::filesystem::exists(base.string() + ".startup") ||
                      // the same image is written twice when linking changes nothing
                      image.linked
                : read_text(base.string() + ".startup") == startup.str();
            if (read_text(base.string() + ".bin") != code || read_text(base.string() + ".entry") != entry || !startup_ok) {
                ++failures;
                std::cerr << stage << (image.linked ? " linked" : " startup") << ": " << base.filename().string()
                          << " differs\n";
            }
        }
    }
    std::cout << images << " images, " << failures << " differ\n";
    return failures == 0u && images > 0u ? 0 : 1;
}
