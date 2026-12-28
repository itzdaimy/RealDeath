#pragma once

#include <filesystem>
#include <string_view>

namespace realdeath {

class Settings {
public:
    explicit Settings(std::filesystem::path place);
    static std::filesystem::path place();

    bool hospital() const;
    bool stretcher() const;
    bool goes_to(std::string_view hospital) const;

private:
    void add(const wchar_t* section, const wchar_t* option) const;
    bool on(const wchar_t* section, const wchar_t* option) const;

    std::filesystem::path file;
};

}
