#include "trials/panel.hpp"

#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>

namespace realdeath {

namespace {

struct Ink {
    float r, g, b, a = 1;
};

constexpr Ink white{0.96f, 0.96f, 0.97f}, grey{0.66f, 0.67f, 0.7f}, red{0.93f, 0.26f, 0.24f};
constexpr float width = 520, margin = 22;

struct Pen {
    const vise_draw_api_v1& api;
    float scale;
    float x;
    float y;

    float measure(std::string_view text, float size) const
    {
        float wide = 0, high = 0;
        api.measure_text_px(api.ctx, vise::view(text), size * scale, VISE_TEXT_WEIGHT_REGULAR, &wide, &high);
        return wide;
    }

    void write(std::string_view text, float at, float size, Ink ink, int weight = VISE_TEXT_WEIGHT_REGULAR, int align = VISE_TEXT_ALIGN_LEFT) const
    {
        api.draw_text_px(api.ctx, at, y, vise::view(text), size * scale, weight, ink.r, ink.g, ink.b, ink.a, align);
    }

    std::vector<std::string> wrap(std::string_view text, float size) const
    {
        std::vector<std::string> lines;
        const float room = (width - 2 * margin) * scale;
        while (!text.empty()) {
            const auto end = text.find(' ');
            const auto word = text.substr(0, end);
            if (lines.empty())
                lines.emplace_back(word);
            else if (const auto longer = lines.back() + " " + std::string(word); measure(longer, size) <= room)
                lines.back() = longer;
            else
                lines.emplace_back(word);
            text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        }
        return lines;
    }

    void paragraph(const std::vector<std::string>& lines, float size, Ink ink)
    {
        for (const auto& line : lines) {
            write(line, x, size, ink);
            y += size * 1.4f * scale;
        }
    }
};

}

void Panel::show(Sheet fresh)
{
    const std::scoped_lock hold(lock);
    sheet = std::move(fresh);
}

void Panel::hide()
{
    const std::scoped_lock hold(lock);
    sheet.reset();
}

void VISE_CALL Panel::draw(void* panel, const vise_draw_api_v1* pen)
{
    constexpr auto needed = offsetof(vise_draw_api_v1, measure_text_px) + sizeof(pen->measure_text_px);
    if (panel && pen && pen->size >= needed && pen->draw_rect && pen->draw_text_px && pen->measure_text_px &&
        std::isfinite(pen->viewport_height) && pen->viewport_height > 0)
        static_cast<const Panel*>(panel)->paint(*pen);
}

void Panel::paint(const vise_draw_api_v1& api) const
{
    std::optional<Sheet> now;
    {
        const std::scoped_lock hold(lock);
        now = sheet;
    }
    if (!now)
        return;
    constexpr float title = 24, text = 17, row = 32, gap = 14;
    const float scale = api.viewport_height / 1080;
    const float left = 40 * scale;
    Pen pen{api, scale, left + margin * scale, 0};
    const auto intro = pen.wrap(now->intro, text);
    const auto status = pen.wrap(now->status, text);
    const auto foot = pen.wrap(now->foot, text);
    const auto part = [&](std::size_t lines) { return lines ? static_cast<float>(lines) * text * 1.4f + gap : 0.f; };
    const float height = margin * 2 + title * 1.6f + part(intro.size()) + part(status.size()) + part(foot.size()) +
                         (now->rows.empty() ? 0 : static_cast<float>(now->rows.size()) * row + gap) + (now->bar ? 10 + gap : 0);
    const float top = 40 * scale;
    api.draw_rect(api.ctx, left, top, width * scale, height * scale, 0.05f, 0.05f, 0.06f, 0.88f, 14 * scale);

    pen.y = top + margin * scale;
    pen.write(now->title, pen.x, title, white, VISE_TEXT_WEIGHT_BOLD);
    pen.y += title * 1.6f * scale;
    const auto paragraph = [&](const std::vector<std::string>& lines, Ink ink) {
        pen.paragraph(lines, text, ink);
        if (!lines.empty())
            pen.y += gap * scale;
    };
    paragraph(intro, white);
    for (const auto& line : now->rows) {
        if (line.chosen)
            api.draw_rect(api.ctx, left + 10 * scale, pen.y, (width - 20) * scale, row * scale, red.r, red.g, red.b, 0.9f, 7 * scale);
        pen.y += (row - text * 1.25f) / 2 * scale;
        pen.write(line.left, pen.x, text, white);
        pen.write(line.right, left + (width - margin) * scale, text, line.chosen ? white : grey, VISE_TEXT_WEIGHT_REGULAR, VISE_TEXT_ALIGN_RIGHT);
        pen.y += (row + text * 1.25f) / 2 * scale;
    }
    if (!now->rows.empty())
        pen.y += gap * scale;
    paragraph(status, grey);
    if (now->bar) {
        const float room = (width - 2 * margin) * scale;
        api.draw_rect(api.ctx, pen.x, pen.y, room, 10 * scale, 1, 1, 1, 0.18f, 5 * scale);
        if (*now->bar > 0.02f)
            api.draw_rect(api.ctx, pen.x, pen.y, room * *now->bar, 10 * scale, red.r, red.g, red.b, 1, 5 * scale);
        pen.y += (10 + gap) * scale;
    }
    paragraph(foot, grey);
}

}
