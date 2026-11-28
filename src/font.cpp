#include "font.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace panel {
namespace {

struct Glyph {
    std::vector<std::vector<Point>> strokes;
};

// The vector grid is 5 x 7.  Below seven design pixels the 1 px strokes start
// to merge and the lowercase half-steps land between pixels, so Auto mode
// switches to this hand-tuned 4 x 7 pixel face instead.
constexpr float kBitmapFontMaxCapHeight = 7.0F;
constexpr int kBitmapGlyphColumns = 4;
constexpr float kBitmapGlyphWidth = static_cast<float>(kBitmapGlyphColumns);
constexpr float kBitmapAdvance = 5.0F;
constexpr int kBitmapCellHeight = 9;
constexpr int kBitmapBaseline = 7;

struct BitmapGlyph {
    // One 4-bit row per scanline.  Bit 3 is the leftmost pixel.
    // Rows 0..6 cover the cap height, rows 7..8 carry descenders.
    std::array<std::uint8_t, kBitmapCellHeight> rows{};
};

std::vector<Point> parseStroke(std::string_view source) {
    std::vector<Point> points;
    std::size_t position = 0;
    while (position < source.size()) {
        while (position < source.size() && source[position] == ' ') {
            ++position;
        }
        if (position >= source.size()) {
            break;
        }
        const std::size_t end = source.find(' ', position);
        const std::string_view token = source.substr(
            position, end == std::string_view::npos ? source.size() - position : end - position);
        const std::size_t comma = token.find(',');
        if (comma == std::string_view::npos) {
            throw std::runtime_error("invalid vector font point");
        }
        const float x = std::stof(std::string(token.substr(0, comma)));
        const float y = std::stof(std::string(token.substr(comma + 1)));
        points.push_back({x, y});
        if (end == std::string_view::npos) {
            break;
        }
        position = end + 1;
    }
    return points;
}

Glyph parseGlyph(std::string_view source) {
    Glyph glyph;
    std::size_t position = 0;
    while (position <= source.size()) {
        const std::size_t end = source.find('|', position);
        const std::string_view stroke =
            source.substr(position, end == std::string_view::npos ? source.size() - position
                                                                  : end - position);
        if (!stroke.empty()) {
            glyph.strokes.push_back(parseStroke(stroke));
        }
        if (end == std::string_view::npos) {
            break;
        }
        position = end + 1;
    }
    return glyph;
}

// Glyph coordinates use a 5 x 7 box: x=0..4, cap top=0, baseline=7,
// descender=9. Each glyph advances 6 units, matching the reference's
// monospaced information display.
const std::unordered_map<char, Glyph>& glyphTable() {
    static const std::unordered_map<char, Glyph> table = [] {
        std::unordered_map<char, Glyph> glyphs;
        const auto add = [&glyphs](char character, std::string_view strokes) {
            glyphs.emplace(character, parseGlyph(strokes));
        };

        add(' ', "");

        add('A', "0,7 0,2 2,0 4,2 4,7|0,4 4,4");
        add('B', "0,0 0,7|0,0 3,0 4,1 4,3 3,4 0,4|3,4 4,5 4,6 3,7 0,7");
        add('C', "4,1 3,0 1,0 0,1 0,6 1,7 3,7 4,6");
        add('D', "0,0 0,7|0,0 3,0 4,1 4,6 3,7 0,7");
        add('E', "4,0 0,0 0,7 4,7|0,4 3,4");
        add('F', "4,0 0,0 0,7|0,4 3,4");
        add('G', "4,1 3,0 1,0 0,1 0,6 1,7 3,7 4,6 4,4 2,4");
        add('H', "0,0 0,7|4,0 4,7|0,4 4,4");
        add('I', "2,0 2,7|1,0 3,0|1,7 3,7");
        add('J', "4,0 4,6 3,7 1,7 0,6");
        add('K', "0,0 0,7|4,0 0,4|1,3 4,7");
        add('L', "0,0 0,7 4,7");
        add('M', "0,7 0,0 2,3 4,0 4,7");
        add('N', "0,7 0,0 4,7 4,0");
        add('O', "1,0 3,0 4,1 4,6 3,7 1,7 0,6 0,1 1,0");
        add('P', "0,7 0,0 3,0 4,1 4,3 3,4 0,4");
        add('Q', "1,0 3,0 4,1 4,6 3,7 1,7 0,6 0,1 1,0|2,5 4,7");
        add('R', "0,7 0,0 3,0 4,1 4,3 3,4 0,4|2,4 4,7");
        // The middle bar sits on y=3.5 (the vertical centre of the 0..7
        // cap-height box) instead of y=4, so the upper and lower bowls have
        // the same visual weight.  The vector grid allows half steps here.
        add('S', "4,1 3,0 1,0 0,1 0,2.6 1,3.5 3,3.5 4,4.4 4,6 3,7 1,7 0,6");
        add('T', "0,0 4,0|2,0 2,7");
        add('U', "0,0 0,6 1,7 3,7 4,6 4,0");
        add('V', "0,0 0,4 2,7 4,4 4,0");
        add('W', "0,0 0,5 1,7 2,4 3,7 4,5 4,0");
        add('X', "0,0 4,7|4,0 0,7");
        add('Y', "0,0 2,3 4,0|2,3 2,7");
        add('Z', "0,0 4,0 0,7 4,7");

        add('a', "4,3 4,7|4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('b', "0,0 0,7|0,4 1,3 3,3 4,4 4,6 3,7 1,7 0,6");
        add('c', "4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('d', "4,0 4,7|4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('e', "0,5 4,5 4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('f', "3,0 2,0 1,1 1,7|0,3 3,3");
        add('g', "4,3 4,8 3,9 1,9 0,8|4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('h', "0,0 0,7|0,4 1,3 3,3 4,4 4,7");
        add('i', "2,1.2 2,1.2|2,3 2,7");
        add('j', "3,1.2 3,1.2|3,3 3,8 2,9 0,9");
        add('k', "0,0 0,7|4,3 0,5|1,4 4,7");
        add('l', "2,0 2,7");
        add('m', "0,7 0,3|0,4 1,3 2,3 2,7|2,4 3,3 4,3 4,7");
        add('n', "0,7 0,3|0,4 1,3 3,3 4,4 4,7");
        add('o', "1,3 3,3 4,4 4,6 3,7 1,7 0,6 0,4 1,3");
        add('p', "0,3 0,9|0,4 1,3 3,3 4,4 4,6 3,7 1,7 0,6");
        add('q', "4,3 4,9|4,4 3,3 1,3 0,4 0,6 1,7 3,7 4,6");
        add('r', "0,7 0,3|0,4 1,3 3,3 4,4");
        add('s', "4,4 3,3 1,3 0,4 1,5 3,5 4,6 3,7 1,7 0,6");
        add('t', "2,0 2,7 3,7|1,3 3,3");
        add('u', "0,3 0,6 1,7 3,7 4,6 4,3");
        add('v', "0,3 2,7 4,3");
        add('w', "0,3 1,7 2,5 3,7 4,3");
        add('x', "0,3 4,7|4,3 0,7");
        add('y', "0,3 2,7|4,3 2,7 1,9");
        add('z', "0,3 4,3 0,7 4,7");

        add('0', "1,0 3,0 4,1 4,6 3,7 1,7 0,6 0,1 1,0");
        add('1', "1,2 2,0 2,7|1,7 3,7");
        add('2', "0,1 1,0 3,0 4,1 4,2 0,7 4,7");
        add('3', "0,0 4,0 2,3|2,3 3,3 4,4 4,6 3,7 1,7 0,6");
        add('4', "3,7 3,0 0,4 4,4");
        add('5', "4,0 0,0 0,3 3,3 4,4 4,6 3,7 1,7 0,6");
        add('6', "4,1 3,0 1,0 0,1 0,6 1,7 3,7 4,6 4,4 3,3 0,3");
        add('7', "0,0 4,0 1,7");
        // Cross at y=3.5 (the vertical centre of the 0..7 box) so the upper
        // and lower loops have the same weight, matching the S correction.
        add('8', "1,0 3,0 4,1 4,2.5 3,3.5 1,3.5 0,2.5 0,1 1,0|"
                 "1,3.5 0,4.5 0,6 1,7 3,7 4,6 4,4.5 3,3.5");
        add('9', "0,6 1,7 3,7 4,6 4,1 3,0 1,0 0,1 0,3 1,4 4,4");

        add('%', "0,1 1,0 2,1 1,2 0,1|2,5 3,4 4,5 3,6 2,5|0,7 4,0");
        add(':', "2,1.5 2,1.5|2,5.5 2,5.5");
        add('.', "2,6.6 2,6.6");
        add('-', "0.5,5 3.5,5");
        add('_', "0,8 4,8");
        add('/', "0,7 4,0");
        add('+', "0,4 4,4|2,2 2,6");
        add('(', "3,0 1,2 1,5 3,7");
        add(')', "1,0 3,2 3,5 1,7");
        add('!', "2,0 2,5|2,6.5 2,6.5");
        add('?', "0,1 1,0 3,0 4,1 4,2 2,4 2,5|2,6.5 2,6.5");
        add(',', "2,6.5 1,8");
        add('\'', "2,0 2,2");
        add('"', "1,0 1,2|3,0 3,2");

        return glyphs;
    }();
    return table;
}

const std::unordered_map<char, BitmapGlyph>& bitmapGlyphTable() {
    static const std::unordered_map<char, BitmapGlyph> table = [] {
        std::unordered_map<char, BitmapGlyph> glyphs;
        const auto add = [&glyphs](
                             char character,
                             std::array<std::uint8_t, kBitmapCellHeight> rows) {
            glyphs.emplace(character, BitmapGlyph{rows});
        };

        add(' ', {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0});
        add('A', {0x7, 0x9, 0x9, 0xF, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('B', {0xE, 0x9, 0x9, 0xE, 0x9, 0x9, 0xE, 0x0, 0x0});
        add('C', {0x7, 0x8, 0x8, 0x8, 0x8, 0x8, 0x7, 0x0, 0x0});
        add('D', {0xE, 0x9, 0x9, 0x9, 0x9, 0x9, 0xE, 0x0, 0x0});
        add('E', {0xF, 0x8, 0x8, 0xE, 0x8, 0x8, 0xF, 0x0, 0x0});
        add('F', {0xF, 0x8, 0x8, 0xE, 0x8, 0x8, 0x8, 0x0, 0x0});
        add('G', {0x7, 0x8, 0x8, 0xB, 0x9, 0x9, 0x7, 0x0, 0x0});
        add('H', {0x9, 0x9, 0x9, 0xF, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('I', {0xE, 0x4, 0x4, 0x4, 0x4, 0x4, 0xE, 0x0, 0x0});
        add('J', {0x3, 0x1, 0x1, 0x1, 0x1, 0x9, 0x6, 0x0, 0x0});
        add('K', {0x9, 0x9, 0xA, 0xC, 0xA, 0x9, 0x9, 0x0, 0x0});
        add('L', {0x8, 0x8, 0x8, 0x8, 0x8, 0x8, 0xF, 0x0, 0x0});
        add('M', {0x9, 0xF, 0xF, 0x9, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('N', {0x9, 0xD, 0xB, 0x9, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('O', {0x6, 0x9, 0x9, 0x9, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('P', {0xE, 0x9, 0x9, 0xE, 0x8, 0x8, 0x8, 0x0, 0x0});
        add('Q', {0x6, 0x9, 0x9, 0x9, 0xA, 0xA, 0x5, 0x0, 0x0});
        add('R', {0xE, 0x9, 0x9, 0xE, 0xA, 0x9, 0x9, 0x0, 0x0});
        add('S', {0x7, 0x8, 0x8, 0x6, 0x1, 0x1, 0xE, 0x0, 0x0});
        add('T', {0xF, 0x4, 0x4, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('U', {0x9, 0x9, 0x9, 0x9, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('V', {0x9, 0x9, 0x9, 0x9, 0x9, 0x6, 0x6, 0x0, 0x0});
        add('W', {0x9, 0x9, 0x9, 0x9, 0xB, 0xF, 0x9, 0x0, 0x0});
        add('X', {0x9, 0x9, 0x6, 0x6, 0x6, 0x9, 0x9, 0x0, 0x0});
        add('Y', {0x9, 0x9, 0x6, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('Z', {0xF, 0x1, 0x2, 0x6, 0x4, 0x8, 0xF, 0x0, 0x0});

        add('a', {0x0, 0x0, 0x6, 0x1, 0x7, 0x9, 0x7, 0x0, 0x0});
        add('b', {0x8, 0x8, 0xE, 0x9, 0x9, 0x9, 0xE, 0x0, 0x0});
        add('c', {0x0, 0x0, 0x6, 0x8, 0x8, 0x8, 0x6, 0x0, 0x0});
        add('d', {0x1, 0x1, 0x7, 0x9, 0x9, 0x9, 0x7, 0x0, 0x0});
        add('e', {0x0, 0x0, 0x6, 0x9, 0xF, 0x8, 0x7, 0x0, 0x0});
        add('f', {0x2, 0x4, 0xE, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('g', {0x0, 0x0, 0x7, 0x9, 0x9, 0x7, 0x1, 0x6, 0x0});
        add('h', {0x8, 0x8, 0xE, 0x9, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('i', {0x4, 0x0, 0x4, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('j', {0x1, 0x0, 0x1, 0x1, 0x1, 0x1, 0x1, 0x9, 0x6});
        add('k', {0x8, 0x8, 0x9, 0xA, 0xC, 0xA, 0x9, 0x0, 0x0});
        add('l', {0xC, 0x4, 0x4, 0x4, 0x4, 0x4, 0x6, 0x0, 0x0});
        add('m', {0x0, 0x0, 0xD, 0xA, 0xA, 0xA, 0xA, 0x0, 0x0});
        add('n', {0x0, 0x0, 0xE, 0x9, 0x9, 0x9, 0x9, 0x0, 0x0});
        add('o', {0x0, 0x0, 0x6, 0x9, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('p', {0x0, 0x0, 0xE, 0x9, 0x9, 0xE, 0x8, 0x8, 0x0});
        add('q', {0x0, 0x0, 0x7, 0x9, 0x9, 0x7, 0x1, 0x1, 0x0});
        add('r', {0x0, 0x0, 0xB, 0xC, 0x8, 0x8, 0x8, 0x0, 0x0});
        add('s', {0x0, 0x0, 0x7, 0x8, 0x6, 0x1, 0xE, 0x0, 0x0});
        add('t', {0x4, 0x4, 0xE, 0x4, 0x4, 0x4, 0x6, 0x0, 0x0});
        add('u', {0x0, 0x0, 0x9, 0x9, 0x9, 0x9, 0x7, 0x0, 0x0});
        add('v', {0x0, 0x0, 0x9, 0x9, 0x9, 0x6, 0x6, 0x0, 0x0});
        add('w', {0x0, 0x0, 0x9, 0x9, 0xA, 0xF, 0x9, 0x0, 0x0});
        add('x', {0x0, 0x0, 0x9, 0x9, 0x6, 0x9, 0x9, 0x0, 0x0});
        add('y', {0x0, 0x0, 0x9, 0x9, 0x9, 0x7, 0x1, 0x6, 0x0});
        add('z', {0x0, 0x0, 0xF, 0x2, 0x4, 0x8, 0xF, 0x0, 0x0});

        add('0', {0x6, 0x9, 0x9, 0x9, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('1', {0x4, 0xC, 0x4, 0x4, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('2', {0x6, 0x9, 0x1, 0x2, 0x4, 0x8, 0xF, 0x0, 0x0});
        add('3', {0xE, 0x1, 0x1, 0x6, 0x1, 0x1, 0xE, 0x0, 0x0});
        add('4', {0x2, 0x6, 0xA, 0xA, 0xF, 0x2, 0x2, 0x0, 0x0});
        add('5', {0xF, 0x8, 0x8, 0xE, 0x1, 0x1, 0xE, 0x0, 0x0});
        add('6', {0x6, 0x8, 0x8, 0xE, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('7', {0xF, 0x1, 0x2, 0x2, 0x4, 0x4, 0x4, 0x0, 0x0});
        add('8', {0x6, 0x9, 0x9, 0x6, 0x9, 0x9, 0x6, 0x0, 0x0});
        add('9', {0x6, 0x9, 0x9, 0x7, 0x1, 0x1, 0x6, 0x0, 0x0});

        add('%', {0x9, 0xA, 0x2, 0x4, 0x4, 0x5, 0x9, 0x0, 0x0});
        add(':', {0x0, 0x0, 0x6, 0x6, 0x0, 0x6, 0x6, 0x0, 0x0});
        add('.', {0x0, 0x0, 0x0, 0x0, 0x0, 0x6, 0x6, 0x0, 0x0});
        add('-', {0x0, 0x0, 0x0, 0xF, 0x0, 0x0, 0x0, 0x0, 0x0});
        add('_', {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0xF, 0x0});
        add('/', {0x1, 0x1, 0x2, 0x2, 0x4, 0x4, 0x8, 0x0, 0x0});
        add('+', {0x0, 0x0, 0x4, 0xF, 0x4, 0x0, 0x0, 0x0, 0x0});
        add('(', {0x2, 0x4, 0x4, 0x4, 0x4, 0x4, 0x2, 0x0, 0x0});
        add(')', {0x4, 0x2, 0x2, 0x2, 0x2, 0x2, 0x4, 0x0, 0x0});
        add('!', {0x6, 0x6, 0x6, 0x6, 0x6, 0x0, 0x6, 0x0, 0x0});
        add('?', {0x6, 0x9, 0x1, 0x2, 0x0, 0x2, 0x0, 0x0, 0x0});
        add(',', {0x0, 0x0, 0x0, 0x0, 0x0, 0x6, 0x6, 0x4, 0x0});
        add('\'', {0x6, 0x6, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0});
        add('"', {0xA, 0xA, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0});

        return glyphs;
    }();
    return table;
}

const BitmapGlyph& bitmapGlyphFor(char character) {
    const auto& table = bitmapGlyphTable();
    const auto it = table.find(character);
    if (it != table.end()) {
        return it->second;
    }
    return table.at('?');
}

bool useBitmapFont(const TextStyle& style, TextMode textMode) {
    if (textMode == TextMode::Vector) {
        return false;
    }
    if (textMode == TextMode::Bitmap) {
        return true;
    }
    if (style.mode == TextMode::Vector) {
        return false;
    }
    if (style.mode == TextMode::Bitmap) {
        return true;
    }
    return style.capHeight <= kBitmapFontMaxCapHeight;
}

const Glyph& glyphFor(char character) {
    const auto& table = glyphTable();
    const auto it = table.find(character);
    if (it != table.end()) {
        return it->second;
    }
    return table.at('?');
}

float glyphScale(const TextStyle& style) {
    return style.capHeight / 7.0F;
}

float advance(const TextStyle& style) {
    return 6.0F * glyphScale(style) + style.tracking;
}

}  // namespace

float measureText(std::string_view text, const TextStyle& style, TextMode textMode) {
    if (text.empty()) {
        return 0.0F;
    }
    if (useBitmapFont(style, textMode)) {
        return static_cast<float>(text.size() - 1U) * kBitmapAdvance + kBitmapGlyphWidth;
    }
    const float penAdvance = advance(style);
    return static_cast<float>(text.size() - 1U) * penAdvance + 4.0F * glyphScale(style);
}

void drawText(Renderer& renderer, std::string_view text, Point baseline, const TextStyle& style) {
    const bool bitmap = useBitmapFont(style, renderer.options().textMode);
    if (text.empty() || style.capHeight <= 0.0F || (!bitmap && style.strokeWidth <= 0.0F)) {
        return;
    }

    const float width = measureText(text, style, renderer.options().textMode);
    float penX = baseline.x;
    if (style.align == TextAlign::Center) {
        penX -= width / 2.0F;
    } else if (style.align == TextAlign::Right) {
        penX -= width;
    }

    if (bitmap) {
        // Snap the baseline and pen to whole design pixels.  Each set bit is
        // then painted as a hard 1:1 pixel (or a clean block on larger
        // outputs), with no coverage blending even when global AA is on.
        int pen = static_cast<int>(std::lround(penX));
        const int top = static_cast<int>(std::lround(baseline.y)) - kBitmapBaseline;
        for (const char character : text) {
            if (character != ' ') {
                const BitmapGlyph& glyph = bitmapGlyphFor(character);
                for (int row = 0; row < kBitmapCellHeight; ++row) {
                    const std::uint8_t bits = glyph.rows[static_cast<std::size_t>(row)];
                    if (bits == 0U) {
                        continue;
                    }
                    int column = 0;
                    while (column < kBitmapGlyphColumns) {
                        if ((bits & (1U << (3 - column))) == 0U) {
                            ++column;
                            continue;
                        }
                        const int start = column;
                        while (column < kBitmapGlyphColumns &&
                               (bits & (1U << (3 - column))) != 0U) {
                            ++column;
                        }
                        renderer.fillPixelRun(pen + start, top + row, column - start,
                                              style.color);
                    }
                }
            }
            pen += static_cast<int>(kBitmapAdvance);
        }
        return;
    }

    const float scale = glyphScale(style);
    const float penAdvance = advance(style);

    const float minDotRadius =
        renderer.options().minStrokeWidth / renderer.viewport().scale / 2.0F;
    const float dotRadius =
        std::max({style.strokeWidth * 0.62F, 0.45F, minDotRadius});
    for (const char character : text) {
        if (character != ' ') {
            const Glyph& glyph = glyphFor(character);
            for (const auto& stroke : glyph.strokes) {
                if (stroke.size() == 1U) {
                    const Point point = stroke.front();
                    renderer.fillCircle(
                        {penX + point.x * scale, baseline.y + (point.y - 7.0F) * scale},
                        dotRadius, style.color);
                    continue;
                }

                std::vector<Point> mapped;
                mapped.reserve(stroke.size());
                for (const Point point : stroke) {
                    mapped.push_back(
                        {penX + point.x * scale, baseline.y + (point.y - 7.0F) * scale});
                }
                renderer.polyline(mapped, style.strokeWidth, style.color);
            }
        }
        penX += penAdvance;
    }
}

}  // namespace panel
