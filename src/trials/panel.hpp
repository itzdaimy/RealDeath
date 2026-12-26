#pragma once

#include <vise.hpp>

#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace realdeath {

struct Row {
    std::string left;
    std::string right;
    bool chosen = false;
};

struct Sheet {
    std::string title;
    std::string intro;
    std::vector<Row> rows;
    std::string status;
    std::optional<float> bar;
    std::string foot;
};

class Panel {
public:
    void show(Sheet fresh);
    void hide();
    static void VISE_CALL draw(void* panel, const vise_draw_api_v1* pen);

private:
    void paint(const vise_draw_api_v1& pen) const;

    mutable std::mutex lock;
    std::optional<Sheet> sheet;
};

}
