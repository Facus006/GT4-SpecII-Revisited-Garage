// DDS pictures in PCSX2 texture packs (engine: formats/dds_reader.h).
#include "test_framework.h"

#include "formats/dds_reader.h"
#include "formats/pcsx2_textures.h"

#include "base/file.h"
#include "formats/texture_pack.h"

#include <cstring>
#include <filesystem>
#include <fstream>

using namespace gt3r;

namespace {

void put32(Bytes& b, size_t at, u32 v) { std::memcpy(b.data() + at, &v, 4); }

Bytes header(u32 w, u32 h, const char* cc) {
    Bytes b(128);
    std::memcpy(b.data(), "DDS ", 4);
    put32(b, 4, 124), put32(b, 12, h), put32(b, 16, w), put32(b, 80, 4);
    std::memcpy(b.data() + 84, cc, 4);
    return b;
}

bool throws(const Bytes& b, u32 max = 8192) {
    try { decode_dds(b, max); } catch (const FormatError&) { return true; }
    return false;
}

} // namespace

TEST(dds_bc3_and_odd_sizes) {
    // Two blocks for 5x3: alpha 128, red; then alpha 128, green.
    Bytes b = header(5, 3, "DXT5");
    for (u32 colour : {0xF800u, 0x07E0u}) {
        const u8 block[16] = {128, 128, 0, 0, 0, 0, 0, 0, u8(colour), u8(colour >> 8), u8(colour), u8(colour >> 8), 0, 0, 0, 0};
        b.insert(b.end(), block, block + 16);
    }
    const PngImage img = decode_dds(b);
    CHECK(img.width == 5 && img.height == 3 && img.rgba.size() == 15);
    CHECK(img.rgba[0] == 0x800000FFu && img.rgba[13] == 0x800000FFu);
    CHECK(img.rgba[4] == 0x8000FF00u && img.rgba[14] == 0x8000FF00u);
    CHECK(throws(b, 4));
    b.pop_back();
    CHECK(throws(b)); // cut short
}

TEST(dds_bgra_and_unknown) {
    Bytes b = header(1, 1, "\0\0\0\0");
    put32(b, 80, 0x41), put32(b, 88, 32), put32(b, 92, 0xFF0000), put32(b, 96, 0xFF00), put32(b, 100, 0xFF), put32(b, 104, 0xFF000000u);
    b.insert(b.end(), {0x33, 0x22, 0x11, 0x80});
    CHECK(decode_dds(b).rgba[0] == 0x80332211u);
    CHECK(throws(header(4, 4, "ABCD")));
    CHECK(throws(Bytes(20)));
}

TEST(dds_names_are_pack_names) {
    const auto png = texture_pack::pcsx2_lookup_name("10009b16b7ff3e76-12024282180abc0b-00005dd4.png");
    const auto dds = texture_pack::pcsx2_lookup_name("10009b16b7ff3e76-12024282180abc0b-00005dd4.DDS");
    CHECK(png && dds && *png == *dds);
    CHECK(!texture_pack::pcsx2_lookup_name("10009b16b7ff3e76-12024282180abc0b-00005dd4-mip1.dds"));
}

TEST(dds_pack_folder_loads) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "gt4r-dds-pack" / "replacements" / "cars";
    fs::create_directories(dir);
    Bytes b = header(4, 4, "DXT5");
    const u8 block[16] = {128, 128, 0, 0, 0, 0, 0, 0, 0x00, 0xF8, 0x00, 0xF8, 0, 0, 0, 0};
    b.insert(b.end(), block, block + 16);
    const fs::path file = dir / "10009b16b7ff3e76-12024282180abc0b-00005dd4.dds";
    std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
    const auto found = texture_pack::pcsx2_pictures_in(dir.parent_path().string());
    CHECK(found.size() == 1);
    if (found.size() != 1) return;
    texture_pack::Pack pack;
    pack.add_pcsx2_file(found[0].first, found[0].second, "test");
    const auto image = pack.find_pcsx2("10009b16b7ff3e76-12024282180abc0b-00001dd4");
    CHECK(image && image->width == 4 && image->rgba[0] == 0x800000FFu);
    fs::remove_all(dir.parent_path().parent_path());
}
