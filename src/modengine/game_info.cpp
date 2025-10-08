#include "modengine/game_info.h"

#include <unordered_map>
#include <optional>
#include <filesystem>

#include <windows.h>
#include <winver.h>

#pragma comment(lib, "version.lib")


namespace modengine {

static const std::unordered_map<std::wstring, GameType> game_type_executables {
    { L"DarkSoulsRemastered.exe", DS_REMASTERED },
    { L"DarkSoulsII.exe", DS2 },
    { L"DarkSoulsIII.exe", DS3 },
    { L"sekiro.exe", SEKIRO },
    { L"eldenring.exe", ELDEN_RING },
    { L"armoredcore6.exe", ARMORED_CORE_6 }
};

static const std::unordered_map<GameType, std::string> game_type_descriptions {
    { DS_REMASTERED, "Dark Souls Remastered" },
    { DS2, "Dark Souls 2: Scholar of The First Sin" },
    { DS3, "Dark Souls 3" },
    { SEKIRO, "Sekiro" },
    { ELDEN_RING, "Elden Ring" },
    { ARMORED_CORE_6, "Armored Core 6" }
};

static std::optional<GameType> game_type_for_exe(const std::wstring& exe_name) {
    auto ty = game_type_executables.find(exe_name);
    if (ty != game_type_executables.end()) {
        return ty->second;
    }

    return std::nullopt;
}

static std::string version_for_file(const std::wstring& exe_path) {

    constexpr auto&& unk = "<UNKNOWN>";

    // stupid api

    DWORD hand = 0;
    DWORD size = GetFileVersionInfoSizeW(exe_path.c_str(), &hand);
    if (!size)
        return unk;

    auto p_version = new uint8_t[size];

    if (!GetFileVersionInfoW(exe_path.c_str(), hand, size, p_version))
        return unk;

    DWORD* p_info = NULL;
    UINT info_size = 0;
    if (!VerQueryValueW(p_version, L"\\VarFileInfo\\Translation", (void**)(&p_info), &info_size))
        return unk;

    wchar_t* p_version_wstring = NULL;
    UINT version_string_size = NULL;

    auto sub_block = std::format(L"\\StringFileInfo\\{0:04x}{1:04x}\\FileVersion", (p_info[0]) & 0xffff, (p_info[0]) >> 16);

    if (!VerQueryValueW(p_version, sub_block.c_str(), (void**)(&p_version_wstring), &version_string_size))
        return unk;

    auto p_version_string = new char[version_string_size];

    std::wcstombs(p_version_string, p_version_wstring, version_string_size);

    std::string res(p_version_string, version_string_size - 1); // version_string_size seems to include null-terminator

    delete[] p_version_string;
    delete[] p_version;

    return std::move(res);
}

using std::filesystem::path;

std::optional<GameInfo> GameInfo::from_current_module()
{
    WCHAR raw_exe_path[MAX_PATH + 1];
    auto exe_path_len = GetModuleFileNameW(NULL, raw_exe_path, MAX_PATH + 1);

    if (exe_path_len == 0) {
        throw std::runtime_error("Unable to determine EXE file of running game");
    }

    const auto exe_path = std::wstring(raw_exe_path);
    const auto exe_name = path(exe_path).filename().wstring();
    const auto ty = game_type_for_exe(exe_name);

    if (!ty) {
        return std::nullopt;
    }

    return GameInfo { *ty, version_for_file(exe_path) };
}

std::string_view GameInfo::description() const {
    return game_type_descriptions.at(type);
}



}
