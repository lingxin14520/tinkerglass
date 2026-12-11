// File/pipe-only bench for the upstream synthetic test card and RGBX decoder.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string_view>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "hdz.h"
#include "hdz_tx.h"

constexpr size_t bank_pairs = 16384;
using Bank = std::array<int16_t, 2 * bank_pairs>;

static int generate(const hdz::Mode &mode) {
    kp::hdztx::Options options;
    options.mode = &mode;
    options.status = kp::hdztx::vtx_byte(mode);
    options.snr_db = 35;
    options.picture = [&mode](int) { return kp::hdztx::test_card(0, mode); };
    kp::hdztx::Transmitter source(options);
    Bank bank;
    for (unsigned i = 0; i < 500; ++i) {
        source.next(bank.data(), nullptr, bank_pairs);
        if (std::fwrite(bank.data(), sizeof(bank[0]), bank.size(), stdout) != bank.size()) return 1;
    }
    return std::fflush(stdout) != 0;
}

static int decode(const char *output, const hdz::Mode &mode) {
    hdz::DecoderOptions options;
    options.offset_hz = 0;
    options.band = mode.band;
    hdz::Decoder decoder(options);
    Bank bank;
    size_t pairs = 0, frames = 0;
    int width = 0, height = 0;
    std::vector<uint8_t> last_frame;
    auto capture = [&](const uint8_t *pixels, const hdz::Mode &mode) {
        width = mode.w;
        height = mode.h;
        last_frame.assign(pixels, pixels + size_t(width) * height * 4);
        ++frames;
    };
    std::chrono::duration<double> elapsed{};
    while (size_t bytes = std::fread(bank.data(), 1, sizeof(bank), stdin)) {
        if (bytes % 4 != 0) return 1;
        const auto start = std::chrono::steady_clock::now();
        decoder.push(bank.data(), bytes / 4, capture);
        elapsed += std::chrono::steady_clock::now() - start;
        pairs += bytes / 4;
    }
    if (std::ferror(stdin)) return 1;
    if (frames) {
        std::ofstream file(output, std::ios::binary);
        file.write(reinterpret_cast<const char *>(last_frame.data()), last_frame.size());
        file.close();
        if (!file) return 1;
    }
    std::printf("{\"pairs\":%zu,\"frames\":%zu,\"width\":%d,\"height\":%d,"
                "\"locked\":%s,\"push_seconds\":%.6f}\n",
                pairs, frames, width, height, decoder.status().locked ? "true" : "false", elapsed.count());
    return 0;
}

int main(int argc, char **argv) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (argc >= 3) {
        const std::string_view name(argv[2]);
        const hdz::Mode *mode = name == "720p60" ? &hdz::k720p60 :
                                name == "540p60" ? &hdz::k540p60 : nullptr;
        if (mode && argc == 3 && std::string_view(argv[1]) == "generate") return generate(*mode);
        if (mode && argc == 4 && std::string_view(argv[1]) == "decode") return decode(argv[3], *mode);
    }
    std::fputs("usage: frame_probe generate MODE | frame_probe decode MODE last.rgbx\n", stderr);
    return 2;
}
