#include "trials/menu.hpp"

namespace realdeath {

void Menu::toggle()
{
    open = !open;
    if (!open)
        return;
    test = bench.running();
    row = 0;
}

std::size_t Menu::rows() const
{
    if (!test)
        return bench.size();
    return bench.running() == test ? 3 : bench[*test].knobs().size() + 1;
}

void Menu::press(Button button, std::uint64_t now)
{
    const auto count = rows();
    switch (button) {
    case Button::up: row = (row + count - 1) % count; break;
    case Button::down: row = (row + 1) % count; break;
    case Button::left:
    case Button::right:
        if (test && bench.running() != test && row > 0)
            bench[*test].turn(row - 1, button == Button::right ? 1 : -1);
        break;
    case Button::select: select(now); break;
    case Button::back:
        if (test && bench.running() != test) {
            row = *test;
            test.reset();
        } else {
            open = false;
        }
        break;
    }
}

void Menu::select(std::uint64_t now)
{
    if (!test) {
        test = row;
        row = 0;
        return;
    }
    if (bench.running() == test) {
        if (row == 2)
            bench.stop();
        else
            bench.judge(row == 0);
        row = 0;
        return;
    }
    if (row > 0)
        return bench[*test].turn(row - 1, 1);
    if (bench.start(*test, now))
        open = false;
}

std::optional<Sheet> Menu::sheet() const
{
    if (open)
        return test ? page(*test) : list();
    return bench.running() ? std::optional(progress(*bench.running())) : std::nullopt;
}

Sheet Menu::list() const
{
    Sheet sheet{"RealDeath " + version, "Do the tests from top to bottom. Turn god mode off first.", {}, {}, {}, {}};
    for (std::size_t i = 0; i < bench.size(); ++i) {
        const auto verdict = bench.verdict(i);
        sheet.rows.push_back({std::string(bench[i].name()),
                              verdict == Bench::Verdict::right ? "Right" : verdict == Bench::Verdict::wrong ? "Wrong" : "Not tested", i == row});
    }
    sheet.foot = "Arrows and Enter. Backspace or F6 closes.";
    return sheet;
}

Sheet Menu::page(std::size_t which) const
{
    const auto& trial = bench[which];
    Sheet sheet{std::string(trial.name()), std::string(trial.steps()), {}, bench.line(), {}, {}};
    if (bench.running() == which) {
        sheet.rows = {{"It looks right", {}, row == 0}, {"It looks wrong", {}, row == 1}, {"Stop without saying", {}, row == 2}};
        sheet.foot = "F6 goes back to the test.";
        return sheet;
    }
    sheet.rows.push_back({"Start", {}, row == 0});
    for (const auto& knob : trial.knobs())
        sheet.rows.push_back({knob.label, "< " + knob.value + " >", sheet.rows.size() == row});
    sheet.foot = "Left and right change a setting. Backspace goes back.";
    return sheet;
}

Sheet Menu::progress(std::size_t which) const
{
    const auto& trial = bench[which];
    return {std::string(trial.name()), trial.goal(), {}, bench.line(), trial.bar(), "F6 when you're done"};
}

}
