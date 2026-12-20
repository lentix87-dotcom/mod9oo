#pragma once
// Самодостаточный декодер GIF без зависимостей от cocos2d/Geode.
// Умеет: disposal methods (0-3), прозрачность, interlace, локальные палитры,
// даунскейл с округлением вверх, лимит памяти по бюджету и пропуск кадров
// (с суммированием задержек), отмену из другого потока.
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gif {

struct Frame {
    std::vector<uint8_t> rgba; // width * height * 4
    float delay = 0.1f;        // секунды
};

struct Result {
    int width = 0;
    int height = 0;
    std::vector<Frame> frames;
};

namespace detail {

inline int rd16(uint8_t const* p) {
    return static_cast<int>(p[0]) | (static_cast<int>(p[1]) << 8);
}

// Пропускает цепочку sub-block'ов до терминатора (0). false — данные оборваны.
inline bool skipSubBlocks(std::vector<uint8_t> const& d, size_t& pos) {
    while (pos < d.size()) {
        size_t len = d[pos++];
        if (len == 0) return true;
        if (pos + len > d.size()) {
            pos = d.size();
            return false;
        }
        pos += len;
    }
    return false;
}

// Быстрый проход по блокам: считает кадры, не распаковывая LZW.
inline size_t countFrames(std::vector<uint8_t> const& d, size_t pos) {
    size_t count = 0;
    while (pos < d.size()) {
        uint8_t b = d[pos++];
        if (b == 0x3B) break;
        if (b == 0x21) {
            if (pos >= d.size()) break;
            ++pos; // label
            if (!skipSubBlocks(d, pos)) break;
        } else if (b == 0x2C) {
            if (pos + 9 > d.size()) break;
            uint8_t ip = d[pos + 8];
            pos += 9;
            if (ip & 0x80) pos += static_cast<size_t>(3) << ((ip & 7) + 1);
            if (pos >= d.size()) break;
            ++pos; // min code size
            if (!skipSubBlocks(d, pos)) break;
            ++count;
        } else {
            break;
        }
    }
    return count;
}

// Классический LZW-декодер GIF. out заранее имеет размер npix и заполнен нулями.
inline void lzwDecode(int minCode, std::vector<uint8_t> const& data, size_t npix, std::vector<uint8_t>& out) {
    int const clearCode = 1 << minCode;
    int const eoiCode = clearCode + 1;
    int next = clearCode + 2;
    int size = minCode + 1;
    int mask = (1 << size) - 1;

    static constexpr int TABLE = 4096;
    uint16_t prefix[TABLE];
    uint8_t suffix[TABLE];
    uint8_t stack[TABLE + 1];
    for (int i = 0; i < TABLE; i++) {
        prefix[i] = 0;
        suffix[i] = static_cast<uint8_t>(i & 0xFF);
    }

    uint32_t bits = 0;
    int nbits = 0;
    size_t pos = 0;
    int old = -1;
    uint8_t first = 0;
    size_t n = 0;

    while (n < npix) {
        while (nbits < size && pos < data.size()) {
            bits |= static_cast<uint32_t>(data[pos++]) << nbits;
            nbits += 8;
        }
        if (nbits < size) break;

        int code = static_cast<int>(bits & static_cast<uint32_t>(mask));
        bits >>= size;
        nbits -= size;

        if (code == clearCode) {
            size = minCode + 1;
            mask = (1 << size) - 1;
            next = clearCode + 2;
            old = -1;
            continue;
        }
        if (code == eoiCode) break;

        if (old == -1) {
            if (code >= clearCode) break; // невалидный первый код
            first = suffix[code];
            out[n++] = first;
            old = code;
            continue;
        }

        int in = code;
        int sp = 0;
        if (code >= next) {
            if (code > next) break; // повреждённые данные
            stack[sp++] = first;
            code = old;
        }
        while (code >= clearCode) {
            if (sp >= TABLE) return;
            stack[sp++] = suffix[code];
            code = prefix[code];
        }
        first = suffix[code];
        stack[sp++] = first;
        while (sp > 0 && n < npix) out[n++] = stack[--sp];

        if (next < TABLE) {
            prefix[next] = static_cast<uint16_t>(old);
            suffix[next] = first;
            ++next;
            if ((next & mask) == 0 && next < TABLE) {
                ++size;
                mask = (1 << size) - 1;
            }
        }
        old = in;
    }
}

inline std::vector<int> interlaceRows(int h) {
    std::vector<int> rows;
    rows.reserve(static_cast<size_t>(h));
    static constexpr int PASS[4][2] = {{0, 8}, {4, 8}, {2, 4}, {1, 2}};
    for (auto const& p : PASS) {
        for (int y = p[0]; y < h; y += p[1]) rows.push_back(y);
    }
    return rows;
}

} // namespace detail

// Декодирует GIF в набор RGBA-кадров (композиция по disposal уже выполнена).
//   maxTargetW — максимальная ширина выходного кадра (даунскейл кратный, с округлением вверх)
//   byteBudget — максимум памяти под все выходные кадры; при превышении часть кадров
//                пропускается, а их задержки добавляются к предыдущему сохранённому кадру
//   cancel     — если выставить true из другого потока, декодирование прервётся (вернёт false)
inline bool decode(std::vector<uint8_t> const& d, int maxTargetW, size_t byteBudget, Result& out,
                   std::atomic<bool> const* cancel = nullptr) {
    using namespace detail;
    out = Result{};

    if (d.size() < 14 || d[0] != 'G' || d[1] != 'I' || d[2] != 'F') return false;
    if (maxTargetW < 1) maxTargetW = 1;

    int const cw = rd16(&d[6]);
    int const ch = rd16(&d[8]);
    if (cw <= 0 || ch <= 0) return false;
    if (static_cast<uint64_t>(cw) * static_cast<uint64_t>(ch) > 8500000ull) return false;

    uint8_t const packed = d[10];
    size_t pos = 13;
    std::vector<uint8_t> gct;
    if (packed & 0x80) {
        size_t n = static_cast<size_t>(3) << ((packed & 7) + 1);
        if (pos + n > d.size()) return false;
        gct.assign(d.begin() + static_cast<std::ptrdiff_t>(pos), d.begin() + static_cast<std::ptrdiff_t>(pos + n));
        pos += n;
    }

    int const ds = std::max(1, (cw + maxTargetW - 1) / maxTargetW);
    int const ow = std::max(1, (cw + ds - 1) / ds);
    int const oh = std::max(1, (ch + ds - 1) / ds);

    size_t const total = countFrames(d, pos);
    if (total == 0) return false;

    size_t const frameBytes = static_cast<size_t>(ow) * static_cast<size_t>(oh) * 4;
    size_t const maxKeep = std::clamp<size_t>(byteBudget / std::max<size_t>(frameBytes, 1), 1, 60);
    size_t const keepEvery = std::max<size_t>(1, (total + maxKeep - 1) / maxKeep);

    std::vector<uint8_t> canvas(static_cast<size_t>(cw) * static_cast<size_t>(ch) * 4, 0);
    std::vector<uint8_t> prevCanvas;
    std::vector<uint8_t> comp;
    std::vector<uint8_t> indices;

    int disposal = 0;
    int trans = -1;
    float delay = 0.1f;
    size_t index = 0;

    while (pos < d.size()) {
        if (cancel && cancel->load(std::memory_order_relaxed)) return false;

        uint8_t const b = d[pos++];
        if (b == 0x3B) break;

        if (b == 0x21) {
            if (pos >= d.size()) break;
            uint8_t const label = d[pos++];
            if (label == 0xF9 && pos + 5 <= d.size() && d[pos] >= 4) {
                uint8_t const gp = d[pos + 1];
                disposal = (gp >> 2) & 7;
                int cs = rd16(&d[pos + 2]);
                trans = (gp & 1) ? static_cast<int>(d[pos + 4]) : -1;
                delay = static_cast<float>(cs <= 1 ? 10 : cs) / 100.f; // как в браузерах
            }
            if (!skipSubBlocks(d, pos)) break;
            continue;
        }
        if (b != 0x2C) break;

        // ---- Image Descriptor ----
        if (pos + 9 > d.size()) break;
        int const left = rd16(&d[pos]);
        int const top = rd16(&d[pos + 2]);
        int const w = rd16(&d[pos + 4]);
        int const h = rd16(&d[pos + 6]);
        uint8_t const ip = d[pos + 8];
        pos += 9;

        std::vector<uint8_t> const* pal = &gct;
        std::vector<uint8_t> lct;
        if (ip & 0x80) {
            size_t n = static_cast<size_t>(3) << ((ip & 7) + 1);
            if (pos + n > d.size()) break;
            lct.assign(d.begin() + static_cast<std::ptrdiff_t>(pos), d.begin() + static_cast<std::ptrdiff_t>(pos + n));
            pos += n;
            pal = &lct;
        }
        bool const interlaced = (ip & 0x40) != 0;

        if (pos >= d.size()) break;
        int const minCode = d[pos++];

        comp.clear();
        while (pos < d.size()) {
            size_t len = d[pos++];
            if (len == 0) break;
            if (pos + len > d.size()) {
                len = d.size() - pos;
            }
            comp.insert(comp.end(), d.begin() + static_cast<std::ptrdiff_t>(pos),
                        d.begin() + static_cast<std::ptrdiff_t>(pos + len));
            pos += len;
        }

        bool const sane = minCode >= 2 && minCode <= 11 && w > 0 && h > 0 &&
                          static_cast<uint64_t>(w) * static_cast<uint64_t>(h) <= 64ull * 1024 * 1024;

        if (disposal == 3) prevCanvas = canvas;

        if (sane) {
            size_t const npix = static_cast<size_t>(w) * static_cast<size_t>(h);
            indices.assign(npix, 0);
            lzwDecode(minCode, comp, npix, indices);

            std::vector<int> rowMap;
            if (interlaced) rowMap = interlaceRows(h);

            for (int row = 0; row < h; row++) {
                int const y = interlaced ? rowMap[static_cast<size_t>(row)] : row;
                int const cy = top + y;
                if (cy < 0 || cy >= ch) continue;
                for (int x = 0; x < w; x++) {
                    int const cx = left + x;
                    if (cx < 0 || cx >= cw) continue;
                    int const ci = indices[static_cast<size_t>(row) * static_cast<size_t>(w) + static_cast<size_t>(x)];
                    if (ci == trans) continue;
                    size_t const po = static_cast<size_t>(ci) * 3;
                    if (po + 2 >= pal->size()) continue;
                    size_t const dst = (static_cast<size_t>(cy) * static_cast<size_t>(cw) + static_cast<size_t>(cx)) * 4;
                    canvas[dst + 0] = (*pal)[po + 0];
                    canvas[dst + 1] = (*pal)[po + 1];
                    canvas[dst + 2] = (*pal)[po + 2];
                    canvas[dst + 3] = 255;
                }
            }
        }

        // ---- Снимок кадра ----
        if (index % keepEvery == 0) {
            Frame f;
            f.delay = delay;
            f.rgba.resize(frameBytes);
            for (int y = 0; y < oh; y++) {
                int const sy = std::min(ch - 1, y * ds + ds / 2);
                for (int x = 0; x < ow; x++) {
                    int const sx = std::min(cw - 1, x * ds + ds / 2);
                    size_t const so = (static_cast<size_t>(sy) * static_cast<size_t>(cw) + static_cast<size_t>(sx)) * 4;
                    size_t const dof = (static_cast<size_t>(y) * static_cast<size_t>(ow) + static_cast<size_t>(x)) * 4;
                    f.rgba[dof + 0] = canvas[so + 0];
                    f.rgba[dof + 1] = canvas[so + 1];
                    f.rgba[dof + 2] = canvas[so + 2];
                    f.rgba[dof + 3] = canvas[so + 3];
                }
            }
            out.frames.push_back(std::move(f));
        } else if (!out.frames.empty()) {
            out.frames.back().delay += delay;
        }
        ++index;

        // ---- Disposal (применяется после показа кадра) ----
        if (disposal == 2 && sane) {
            for (int y = std::max(0, top); y < std::min(ch, top + h); y++) {
                for (int x = std::max(0, left); x < std::min(cw, left + w); x++) {
                    size_t const o = (static_cast<size_t>(y) * static_cast<size_t>(cw) + static_cast<size_t>(x)) * 4;
                    canvas[o] = canvas[o + 1] = canvas[o + 2] = canvas[o + 3] = 0;
                }
            }
        } else if (disposal == 3 && prevCanvas.size() == canvas.size()) {
            canvas = prevCanvas;
        }

        // GCE действует только на следующий кадр
        disposal = 0;
        trans = -1;
        delay = 0.1f;
    }

    out.width = ow;
    out.height = oh;
    return !out.frames.empty();
}

} // namespace gif
