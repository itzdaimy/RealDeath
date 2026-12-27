#pragma once

#include <filesystem>

namespace realdeath {

class Settings {
public:
    explicit Settings(std::filesystem::path place);
    static std::filesystem::path place();

    bool hospital() const { return on(L"hospital"); }

private:
    bool on(const wchar_t* option) const;

    std::filesystem::path file;
};

}
