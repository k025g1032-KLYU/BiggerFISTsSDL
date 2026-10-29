#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <ShlObj.h>

#include "Gameplay/Combat/EncounterConfig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace {
enum ControlId {
    OpenFolder = 100, Day1, Day2, Validate, Save, Test,
    WaveList = 120, AddWave, RemoveWave, RaiseWave, LowerWave, ApplyWave,
    GroupList = 140, AddGroup, RemoveGroup, RaiseGroup, LowerGroup, ApplyGroup,
    WaveId = 200, MaximumActive, MaximumMissile, MaximumBomber,
    MaximumCharge, FirstDelay, InitialInterval, PeriodicInterval,
    RespawnDelay, InterWaveDelay, WaitProjectiles,
    GroupType = 300, GroupTotal, GroupInitial, GroupLane,
    FolderLabel = 400
};

std::wstring Wide(const std::string& value) {
    if (value.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(),
        static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) return L"Invalid UTF-8 text";
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(),
        static_cast<int>(value.size()), result.data(), size);
    return result;
}

std::string Utf8(const std::wstring& value) {
    if (value.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(),
        static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
        result.data(), size, nullptr, nullptr);
    return result;
}

std::wstring Text(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring value(length + 1, L'\0');
    GetWindowTextW(control, value.data(), length + 1);
    value.resize(length);
    return value;
}

bool Number(const std::wstring& text, int& value) {
    wchar_t* end = nullptr;
    const long parsed = wcstol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != L'\0' ||
        parsed < -1000000 || parsed > 1000000) return false;
    value = static_cast<int>(parsed);
    return true;
}

bool Number(const std::wstring& text, float& value) {
    wchar_t* end = nullptr;
    const float parsed = wcstof(text.c_str(), &end);
    if (end == text.c_str() || *end != L'\0' || !std::isfinite(parsed))
        return false;
    value = parsed;
    return true;
}

std::wstring Display(float value) {
    wchar_t buffer[64]{};
    swprintf_s(buffer, L"%.6g", static_cast<double>(value));
    return buffer;
}

HWND Control(HWND parent, const wchar_t* kind, const wchar_t* label,
    DWORD style, int x, int y, int width, int height, int id) {
    return CreateWindowExW(0, kind, label, WS_CHILD | WS_VISIBLE | style,
        x, y, width, height, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
}

class Editor {
public:
    explicit Editor(HWND window) : window_(window) { CreateControls(); }

    bool LoadFolder(const std::filesystem::path& directory) {
        std::array<EncounterConfig, 2> loaded;
        std::string error;
        for (int day = 0; day < 2; ++day) {
            if (!LoadEncounterConfig(directory / FileName(day), loaded[day], error)) {
                MessageBoxW(window_, Wide(error).c_str(), L"Open encounter folder",
                    MB_OK | MB_ICONERROR);
                return false;
            }
        }
        folder_ = directory;
        configs_ = std::move(loaded);
        loaded_ = true;
        dirty_ = {};
        day_ = wave_ = 0;
        group_ = 0;
        waveFieldsChanged_ = groupFieldsChanged_ = false;
        SetWindowTextW(GetDlgItem(window_, FolderLabel), folder_.c_str());
        Refresh();
        return true;
    }

    bool HasUnsavedChanges() const {
        return dirty_[0] || dirty_[1] || waveFieldsChanged_ || groupFieldsChanged_;
    }

    void Command(int id, int notification) {
        if (loading_) return;
        if (!loaded_ && id != OpenFolder) return;
        if (id >= WaveId && id <= InterWaveDelay && notification == EN_CHANGE) {
            waveFieldsChanged_ = true;
            return;
        }
        if ((id == GroupTotal || id == GroupInitial) && notification == EN_CHANGE) {
            groupFieldsChanged_ = true;
            return;
        }
        if ((id == GroupType || id == GroupLane) && notification == CBN_SELCHANGE) {
            groupFieldsChanged_ = true;
            InvalidateRect(window_, nullptr, FALSE);
            return;
        }
        if (id == WaitProjectiles && notification == BN_CLICKED) {
            waveFieldsChanged_ = true;
            return;
        }
        if (id == WaveList && notification == LBN_SELCHANGE) {
            const int next = static_cast<int>(SendMessageW(GetDlgItem(window_, WaveList),
                LB_GETCURSEL, 0, 0));
            if (next < 0) return;
            if (!CommitFields()) {
                SendMessageW(GetDlgItem(window_, WaveList), LB_SETCURSEL, wave_, 0);
                return;
            }
            wave_ = next;
            group_ = 0;
            Refresh();
            return;
        }
        if (id == GroupList && notification == LBN_SELCHANGE) {
            const int next = static_cast<int>(SendMessageW(GetDlgItem(window_, GroupList),
                LB_GETCURSEL, 0, 0));
            if (next < 0) return;
            if (!CommitGroup()) {
                SendMessageW(GetDlgItem(window_, GroupList), LB_SETCURSEL, group_, 0);
                return;
            }
            group_ = next;
            RefreshGroups();
            return;
        }
        if (notification != BN_CLICKED) return;
        if (id == OpenFolder) { ChooseFolder(); return; }
        if (id == Day1 || id == Day2) {
            if (CommitFields()) {
                day_ = id == Day1 ? 0 : 1;
                wave_ = group_ = 0;
                Refresh();
            }
            return;
        }
        if (id == ApplyWave) { if (CommitWave()) Refresh(); return; }
        if (id == ApplyGroup) { if (CommitGroup()) RefreshGroups(); return; }
        if (id == AddWave || id == RemoveWave || id == RaiseWave || id == LowerWave) {
            EditWaves(id);
            return;
        }
        if (id == AddGroup || id == RemoveGroup || id == RaiseGroup || id == LowerGroup) {
            EditGroups(id);
            return;
        }
        if (id == Validate) {
            if (!CommitFields()) return;
            std::string error;
            const bool valid = ValidateEncounterConfig(configs_[day_], error);
            MessageBoxW(window_, valid ? L"Encounter data is valid." : Wide(error).c_str(),
                L"Validate encounter", MB_OK | (valid ? MB_ICONINFORMATION : MB_ICONERROR));
            return;
        }
        if (id == Save) { SaveCurrent(); return; }
        if (id == Test) TestCurrent();
    }

    void Paint(HDC dc) const {
        const int left = 895;
        const int top = 405;
        SetBkMode(dc, TRANSPARENT);
        constexpr wchar_t heading[] = L"Five deployment lanes (viewed from Base)";
        TextOutW(dc, left, top - 27, heading,
            static_cast<int>(std::size(heading) - 1));
        const int selected = group_ >= 0 && !configs_[day_].waves.empty() &&
            group_ < static_cast<int>(configs_[day_].waves[wave_].spawns.size())
            ? static_cast<int>(SendMessageW(GetDlgItem(window_, GroupLane), CB_GETCURSEL, 0, 0))
            : -1;
        for (int lane = 0; lane < 5; ++lane) {
            RECT box{left + lane * 73, top, left + lane * 73 + 67, top + 125};
            HBRUSH brush = CreateSolidBrush(lane == selected
                ? RGB(117, 188, 222) : RGB(230, 234, 238));
            FillRect(dc, &box, brush);
            DeleteObject(brush);
            Rectangle(dc, box.left, box.top, box.right, box.bottom);
            const std::wstring label = L"Lane " + std::to_wstring(lane);
            TextOutW(dc, box.left + 8, box.top + 53, label.c_str(),
                static_cast<int>(label.size()));
        }
        TextOutW(dc, left, top + 137, L"Enemy entry", 11);
        TextOutW(dc, left, top + 157, L"Base / player", 13);
    }

private:
    static const wchar_t* FileName(int day) {
        return day == 0 ? L"day1-encounter.cfg" : L"day2-encounter.cfg";
    }

    void Message(const std::string& error) const {
        MessageBoxW(window_, Wide(error).c_str(), L"Encounter Editor", MB_OK | MB_ICONERROR);
    }

    void CreateControls() {
        Control(window_, L"BUTTON", L"Open folder", BS_PUSHBUTTON,
            18, 15, 110, 28, OpenFolder);
        Control(window_, L"BUTTON", L"Day 1", BS_PUSHBUTTON,
            140, 15, 95, 28, Day1);
        Control(window_, L"BUTTON", L"Day 2", BS_PUSHBUTTON,
            240, 15, 95, 28, Day2);
        Control(window_, L"BUTTON", L"Validate", BS_PUSHBUTTON,
            875, 15, 100, 28, Validate);
        Control(window_, L"BUTTON", L"Save", BS_PUSHBUTTON,
            983, 15, 100, 28, Save);
        Control(window_, L"BUTTON", L"Test preview", BS_PUSHBUTTON,
            1091, 15, 130, 28, Test);
        Control(window_, L"STATIC", L"No folder opened", SS_LEFT,
            18, 50, 1200, 24, FolderLabel);

        Control(window_, L"STATIC", L"Waves", SS_LEFT, 18, 83, 200, 20, 0);
        Control(window_, L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
            18, 105, 218, 425, WaveList);
        int x = 18;
        for (const auto& button : std::array<std::pair<const wchar_t*, int>, 4>{{
                 {L"Add", AddWave}, {L"Delete", RemoveWave},
                 {L"Up", RaiseWave}, {L"Down", LowerWave}}}) {
            Control(window_, L"BUTTON", button.first, BS_PUSHBUTTON,
                x, 540, 51, 28, button.second);
            x += 55;
        }

        Control(window_, L"STATIC", L"Wave settings", SS_LEFT, 255, 83, 280, 20, 0);
        const std::array<std::pair<const wchar_t*, int>, 10> fields{{
            {L"Wave ID", WaveId}, {L"Maximum active", MaximumActive},
            {L"Missile capacity", MaximumMissile}, {L"Bomber capacity", MaximumBomber},
            {L"Charge capacity", MaximumCharge}, {L"First delay (s)", FirstDelay},
            {L"Initial interval (s)", InitialInterval},
            {L"Periodic interval (s)", PeriodicInterval},
            {L"Defeat respawn (s)", RespawnDelay},
            {L"Next wave delay (s)", InterWaveDelay}}};
        for (std::size_t index = 0; index < fields.size(); ++index) {
            const int y = 110 + static_cast<int>(index) * 37;
            Control(window_, L"STATIC", fields[index].first, SS_LEFT,
                255, y + 3, 175, 23, 0);
            Control(window_, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL,
                435, y, 125, 25, fields[index].second);
        }
        Control(window_, L"BUTTON", L"Wait for projectiles", BS_AUTOCHECKBOX,
            255, 488, 220, 27, WaitProjectiles);
        Control(window_, L"BUTTON", L"Apply wave", BS_PUSHBUTTON,
            255, 540, 130, 28, ApplyWave);

        Control(window_, L"STATIC", L"Spawn groups", SS_LEFT, 585, 83, 270, 20, 0);
        Control(window_, L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOTIFY,
            585, 105, 278, 425, GroupList);
        x = 585;
        for (const auto& button : std::array<std::pair<const wchar_t*, int>, 4>{{
                 {L"Add", AddGroup}, {L"Delete", RemoveGroup},
                 {L"Up", RaiseGroup}, {L"Down", LowerGroup}}}) {
            Control(window_, L"BUTTON", button.first, BS_PUSHBUTTON,
                x, 540, 66, 28, button.second);
            x += 70;
        }

        Control(window_, L"STATIC", L"Selected spawn group", SS_LEFT,
            895, 83, 330, 23, 0);
        Control(window_, L"STATIC", L"Enemy", SS_LEFT, 895, 113, 110, 23, 0);
        HWND type = Control(window_, L"COMBOBOX", L"",
            CBS_DROPDOWNLIST | WS_VSCROLL, 1012, 108, 210, 150, GroupType);
        for (const wchar_t* name : {L"MissileUnit", L"Bomber", L"ChargeUnit"})
            SendMessageW(type, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        const std::array<std::pair<const wchar_t*, int>, 2> groupFields{{
            {L"Total", GroupTotal}, {L"Initial", GroupInitial}}};
        for (std::size_t index = 0; index < groupFields.size(); ++index) {
            const int y = 148 + static_cast<int>(index) * 39;
            Control(window_, L"STATIC", groupFields[index].first, SS_LEFT,
                895, y + 3, 110, 23, 0);
            Control(window_, L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL,
                1012, y, 210, 25, groupFields[index].second);
        }
        Control(window_, L"STATIC", L"Lane", SS_LEFT, 895, 229, 110, 23, 0);
        HWND lane = Control(window_, L"COMBOBOX", L"",
            CBS_DROPDOWNLIST | WS_VSCROLL, 1012, 225, 210, 150, GroupLane);
        for (int index = 0; index < 5; ++index) {
            const std::wstring label = std::to_wstring(index);
            SendMessageW(lane, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        Control(window_, L"BUTTON", L"Apply group", BS_PUSHBUTTON,
            895, 273, 130, 28, ApplyGroup);
        Control(window_, L"STATIC",
            L"0 = left edge, 2 = center, 4 = right edge.", SS_LEFT,
            895, 315, 350, 23, 0);
        Control(window_, L"STATIC",
            L"Changes take effect when the battle restarts.", SS_LEFT,
            18, 605, 900, 23, 0);
    }

    void SetField(int id, const std::wstring& value) {
        SetWindowTextW(GetDlgItem(window_, id), value.c_str());
    }

    void Refresh() {
        loading_ = true;
        SetWindowTextW(window_, day_ == 0
            ? L"BiggerFISTs Encounter Editor - Day 1"
            : L"BiggerFISTs Encounter Editor - Day 2");
        const auto& waves = configs_[day_].waves;
        HWND list = GetDlgItem(window_, WaveList);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (std::size_t index = 0; index < waves.size(); ++index) {
            const std::wstring label = std::to_wstring(index + 1) + L". " +
                Wide(waves[index].id);
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        if (!waves.empty()) {
            wave_ = std::clamp(wave_, 0, static_cast<int>(waves.size()) - 1);
            SendMessageW(list, LB_SETCURSEL, wave_, 0);
            const BattleWave& wave = waves[wave_];
            SetField(WaveId, Wide(wave.id));
            SetField(MaximumActive, std::to_wstring(wave.maximumActive));
            SetField(MaximumMissile, std::to_wstring(wave.maximumActiveByType[0]));
            SetField(MaximumBomber, std::to_wstring(wave.maximumActiveByType[1]));
            SetField(MaximumCharge, std::to_wstring(wave.maximumActiveByType[2]));
            SetField(FirstDelay, Display(wave.firstSpawnDelay));
            SetField(InitialInterval, Display(wave.initialSpawnInterval));
            SetField(PeriodicInterval, Display(wave.periodicSpawnInterval));
            SetField(RespawnDelay, Display(wave.defeatRespawnDelay));
            SetField(InterWaveDelay, Display(wave.interWaveDelay));
            SendMessageW(GetDlgItem(window_, WaitProjectiles), BM_SETCHECK,
                wave.waitForProjectiles ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        waveFieldsChanged_ = false;
        RefreshGroups();
        UpdateDayLabels();
        loading_ = false;
    }

    void RefreshGroups() {
        loading_ = true;
        const auto& groups = configs_[day_].waves[wave_].spawns;
        HWND list = GetDlgItem(window_, GroupList);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const EnemySpawnPlan& plan : groups) {
            const wchar_t* name = plan.type == BattleEnemyType::MissileUnit
                ? L"MissileUnit" : plan.type == BattleEnemyType::Bomber
                ? L"Bomber" : L"ChargeUnit";
            const std::wstring label = std::wstring(name) + L"  total " +
                std::to_wstring(plan.total) + L"  lane " + std::to_wstring(plan.lane);
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        if (!groups.empty()) {
            group_ = std::clamp(group_, 0, static_cast<int>(groups.size()) - 1);
            SendMessageW(list, LB_SETCURSEL, group_, 0);
            const EnemySpawnPlan& plan = groups[group_];
            SendMessageW(GetDlgItem(window_, GroupType), CB_SETCURSEL,
                static_cast<WPARAM>(BattleEnemyTypeIndex(plan.type)), 0);
            SetField(GroupTotal, std::to_wstring(plan.total));
            SetField(GroupInitial, std::to_wstring(plan.initial));
            SendMessageW(GetDlgItem(window_, GroupLane), CB_SETCURSEL, plan.lane, 0);
        } else {
            group_ = -1;
            SetField(GroupTotal, L"");
            SetField(GroupInitial, L"");
            SendMessageW(GetDlgItem(window_, GroupType), CB_SETCURSEL,
                static_cast<WPARAM>(-1), 0);
            SendMessageW(GetDlgItem(window_, GroupLane), CB_SETCURSEL,
                static_cast<WPARAM>(-1), 0);
        }
        groupFieldsChanged_ = false;
        loading_ = false;
        InvalidateRect(window_, nullptr, FALSE);
    }

    void UpdateDayLabels() const {
        SetWindowTextW(GetDlgItem(window_, Day1), dirty_[0] ? L"Day 1 *" : L"Day 1");
        SetWindowTextW(GetDlgItem(window_, Day2), dirty_[1] ? L"Day 2 *" : L"Day 2");
    }

    bool CommitWave() {
        if (!waveFieldsChanged_) return true;
        BattleWave updated = configs_[day_].waves[wave_];
        updated.id = Utf8(Text(GetDlgItem(window_, WaveId)));
        const bool valid = Number(Text(GetDlgItem(window_, MaximumActive)), updated.maximumActive) &&
            Number(Text(GetDlgItem(window_, MaximumMissile)), updated.maximumActiveByType[0]) &&
            Number(Text(GetDlgItem(window_, MaximumBomber)), updated.maximumActiveByType[1]) &&
            Number(Text(GetDlgItem(window_, MaximumCharge)), updated.maximumActiveByType[2]) &&
            Number(Text(GetDlgItem(window_, FirstDelay)), updated.firstSpawnDelay) &&
            Number(Text(GetDlgItem(window_, InitialInterval)), updated.initialSpawnInterval) &&
            Number(Text(GetDlgItem(window_, PeriodicInterval)), updated.periodicSpawnInterval) &&
            Number(Text(GetDlgItem(window_, RespawnDelay)), updated.defeatRespawnDelay) &&
            Number(Text(GetDlgItem(window_, InterWaveDelay)), updated.interWaveDelay);
        if (!valid) {
            Message("Wave fields contain an invalid number");
            return false;
        }
        updated.waitForProjectiles = SendMessageW(GetDlgItem(window_, WaitProjectiles),
            BM_GETCHECK, 0, 0) == BST_CHECKED;
        configs_[day_].waves[wave_] = std::move(updated);
        waveFieldsChanged_ = false;
        dirty_[day_] = true;
        UpdateDayLabels();
        return true;
    }

    bool CommitGroup() {
        if (!groupFieldsChanged_ || group_ < 0) return true;
        EnemySpawnPlan updated = configs_[day_].waves[wave_].spawns[group_];
        const int type = static_cast<int>(SendMessageW(GetDlgItem(window_, GroupType),
            CB_GETCURSEL, 0, 0));
        const int lane = static_cast<int>(SendMessageW(GetDlgItem(window_, GroupLane),
            CB_GETCURSEL, 0, 0));
        if (type < 0 || type > 2 || lane < 0 || lane > 4 ||
            !Number(Text(GetDlgItem(window_, GroupTotal)), updated.total) ||
            !Number(Text(GetDlgItem(window_, GroupInitial)), updated.initial)) {
            Message("Spawn group contains an invalid value");
            return false;
        }
        updated.type = static_cast<BattleEnemyType>(type);
        updated.lane = lane;
        configs_[day_].waves[wave_].spawns[group_] = updated;
        groupFieldsChanged_ = false;
        dirty_[day_] = true;
        UpdateDayLabels();
        return true;
    }

    bool CommitFields() { return CommitGroup() && CommitWave(); }

    void EditWaves(int command) {
        if (!CommitFields()) return;
        auto& waves = configs_[day_].waves;
        if (command == AddWave) {
            BattleWave wave;
            int number = static_cast<int>(waves.size()) + 1;
            for (;;) {
                wave.id = std::string(day_ == 0 ? "day1_wave" : "day2_wave") +
                    std::to_string(number++);
                bool used = false;
                for (const BattleWave& existing : waves) used |= existing.id == wave.id;
                if (!used) break;
            }
            wave.maximumActive = 1;
            wave.maximumActiveByType = {1, 0, 0};
            wave.firstSpawnDelay = 0.25f;
            wave.defeatRespawnDelay = 3.0f;
            wave.interWaveDelay = 2.0f;
            wave.spawns.push_back({BattleEnemyType::MissileUnit, 1, 1, 2});
            waves.push_back(wave);
            wave_ = static_cast<int>(waves.size()) - 1;
        } else if (command == RemoveWave) {
            if (waves.size() <= 1) {
                Message("An encounter needs at least one wave");
                return;
            }
            waves.erase(waves.begin() + wave_);
            wave_ = std::min(wave_, static_cast<int>(waves.size()) - 1);
        } else if (command == RaiseWave && wave_ > 0) {
            std::swap(waves[wave_], waves[wave_ - 1]);
            --wave_;
        } else if (command == LowerWave && wave_ + 1 < static_cast<int>(waves.size())) {
            std::swap(waves[wave_], waves[wave_ + 1]);
            ++wave_;
        } else return;
        group_ = 0;
        dirty_[day_] = true;
        Refresh();
    }

    void EditGroups(int command) {
        if (!CommitFields()) return;
        BattleWave& wave = configs_[day_].waves[wave_];
        auto& groups = wave.spawns;
        if (command == AddGroup) {
            groups.push_back({BattleEnemyType::MissileUnit, 1, 1, 2});
            wave.maximumActiveByType[0] = std::max(wave.maximumActiveByType[0], 1);
            group_ = static_cast<int>(groups.size()) - 1;
        } else if (command == RemoveGroup) {
            if (groups.size() <= 1) {
                Message("A wave needs at least one spawn group");
                return;
            }
            groups.erase(groups.begin() + group_);
            group_ = std::min(group_, static_cast<int>(groups.size()) - 1);
        } else if (command == RaiseGroup && group_ > 0) {
            std::swap(groups[group_], groups[group_ - 1]);
            --group_;
        } else if (command == LowerGroup && group_ + 1 < static_cast<int>(groups.size())) {
            std::swap(groups[group_], groups[group_ + 1]);
            ++group_;
        } else return;
        dirty_[day_] = true;
        Refresh();
    }

    bool SaveCurrent() {
        if (!CommitFields()) return false;
        std::string error;
        if (!SaveEncounterConfig(folder_ / FileName(day_), configs_[day_], error)) {
            Message(error);
            return false;
        }
        dirty_[day_] = false;
        UpdateDayLabels();
        return true;
    }

    void TestCurrent() {
        if (!CommitFields()) return;
        if (dirty_[day_]) {
            if (MessageBoxW(window_, L"Save this day before testing?",
                    L"Test preview", MB_YESNO | MB_ICONQUESTION) != IDYES ||
                !SaveCurrent()) return;
        }
        wchar_t module[MAX_PATH]{};
        GetModuleFileNameW(nullptr, module, MAX_PATH);
        const std::filesystem::path game =
            std::filesystem::path(module).parent_path() / L"BiggerFISTsSDL.exe";
        if (!std::filesystem::exists(game)) {
            Message("BiggerFISTsSDL.exe must be built beside EncounterEditor.exe");
            return;
        }
        std::wstring command = L"\"" + game.wstring() + L"\" --battle-preview=" +
            std::wstring(day_ == 0 ? L"day1" : L"day2") +
            L" --encounter-dir=\"" + folder_.wstring() + L"\"";
        STARTUPINFOW startup{sizeof(startup)};
        PROCESS_INFORMATION process{};
        const std::wstring working = game.parent_path().wstring();
        if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE,
                0, nullptr, working.c_str(), &startup, &process)) {
            Message("Could not start the battle preview");
            return;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    void ChooseFolder() {
        if (HasUnsavedChanges() && MessageBoxW(window_,
                L"Discard unsaved changes from both days?", L"Open folder",
                MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        BROWSEINFOW browse{};
        browse.hwndOwner = window_;
        browse.lpszTitle = L"Choose the folder containing day1-encounter.cfg and day2-encounter.cfg";
        browse.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE item = SHBrowseForFolderW(&browse);
        if (!item) return;
        wchar_t path[MAX_PATH]{};
        const bool valid = SHGetPathFromIDListW(item, path) != FALSE;
        CoTaskMemFree(item);
        if (valid) LoadFolder(path);
    }

    HWND window_ = nullptr;
    std::filesystem::path folder_;
    std::array<EncounterConfig, 2> configs_{};
    std::array<bool, 2> dirty_{};
    int day_ = 0;
    int wave_ = 0;
    int group_ = 0;
    bool loading_ = false;
    bool loaded_ = false;
    bool waveFieldsChanged_ = false;
    bool groupFieldsChanged_ = false;
};

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* editor = reinterpret_cast<Editor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE:
        editor = new Editor(window);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(editor));
        return 0;
    case WM_COMMAND:
        if (editor) editor->Command(LOWORD(wparam), HIWORD(wparam));
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        if (editor) editor->Paint(dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CLOSE:
        if (editor && editor->HasUnsavedChanges() && MessageBoxW(window,
                L"Discard unsaved changes?", L"Close Encounter Editor",
                MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        delete editor;
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

std::filesystem::path DefaultFolder(const std::filesystem::path& executable) {
    const auto current = std::filesystem::current_path() / L"config";
    if (std::filesystem::exists(current / L"day1-encounter.cfg")) return current;
    const auto source = executable.parent_path().parent_path().parent_path() / L"config";
    if (std::filesystem::exists(source / L"day1-encounter.cfg")) return source;
    return executable.parent_path();
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = L"BiggerFISTsEncounterEditor";
    RegisterClassW(&windowClass);
    HWND window = CreateWindowW(windowClass.lpszClassName, L"BiggerFISTs Encounter Editor",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1270, 695,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    wchar_t module[MAX_PATH]{};
    GetModuleFileNameW(nullptr, module, MAX_PATH);
    auto* editor = reinterpret_cast<Editor*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    editor->LoadFolder(DefaultFolder(module));
    ShowWindow(window, show);
    UpdateWindow(window);
    MSG event{};
    while (GetMessageW(&event, nullptr, 0, 0) > 0) {
        TranslateMessage(&event);
        DispatchMessageW(&event);
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return static_cast<int>(event.wParam);
}
