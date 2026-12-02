#pragma once

#include <cstddef>
#include <cstdint>

namespace GameMenu
{
enum class Mode : uint8_t
{
    FreeDrive = 0,
    TimeAttack,
    AutoLap,
    AutoLapRails,
    Race
};

enum class MenuScreen : uint8_t
{
    Mode = 0,
    Track,
    Car,
    Confirm
};

enum class Input : uint8_t
{
    None = 0,
    Previous,
    Next,
    Accept,
    Back
};

enum class Action : uint8_t
{
    None = 0,
    Redraw,
    Launch
};

struct ModeEntry
{
    Mode id;
    const char* name;
    bool available;
};

struct TrackEntry
{
    uint8_t id;
    const char* name;
    const char* assetKey;
    uint16_t startLineSegmentId;
    bool available;
};

struct CarEntry
{
    uint8_t id;
    const char* name;
    const char* const* paths;
    size_t pathCount;
    const char* const* previewPaths;
    size_t previewPathCount;
    bool available;
};

inline constexpr const char* kCar1Paths[] = {
    "CD/DATA/F1LOD1.NYA;1", "CD/DATA/F1LOD1.NYA",
    "DATA/F1LOD1.NYA;1", "DATA/F1LOD1.NYA",
    "F1LOD1.NYA;1", "F1LOD1.NYA"
};
inline constexpr const char* kCar1PreviewPaths[] = {
    "CD/DATA/CSEL.NYA;1", "CD/DATA/CSEL.NYA",
    "DATA/CSEL.NYA;1", "DATA/CSEL.NYA",
    "CSEL.NYA;1", "CSEL.NYA"
};

// Add new choices here. Their asset loader and race rules must be ready before
// changing available to true; a visible but unavailable entry cannot launch.
inline constexpr ModeEntry kModes[] = {
    {Mode::FreeDrive, "TREINO LIVRE", true},
    {Mode::TimeAttack, "TIME ATTACK", true},
    {Mode::AutoLap, "AUTO LAP", true},
    {Mode::AutoLapRails, "AUTO LAP TRILHOS", true},
    {Mode::Race, "CORRIDA RAPIDA", true}
};
inline constexpr TrackEntry kTracks[] = {
    {1u, "INTERLAGOS", "interlagos", 13u, true}
};
inline constexpr CarEntry kCars[] = {
    {1u, "CARRO 1", kCar1Paths, sizeof(kCar1Paths) / sizeof(kCar1Paths[0]),
     kCar1PreviewPaths, sizeof(kCar1PreviewPaths) / sizeof(kCar1PreviewPaths[0]), true}
};

constexpr size_t ModeCount() { return sizeof(kModes) / sizeof(kModes[0]); }
constexpr size_t TrackCount() { return sizeof(kTracks) / sizeof(kTracks[0]); }
constexpr size_t CarCount() { return sizeof(kCars) / sizeof(kCars[0]); }
constexpr bool StartsAutoLap(Mode mode)
{
    return mode == Mode::AutoLap || mode == Mode::AutoLapRails;
}
constexpr bool StartsRailAutoLap(Mode mode) { return mode == Mode::AutoLapRails; }
constexpr bool StartsFastRace(Mode mode) { return mode == Mode::Race; }
constexpr bool UsesTimeAttackSession(Mode mode)
{
    return mode == Mode::TimeAttack || mode == Mode::Race;
}
constexpr bool AllowsAutoLapInputToggle(Mode mode)
{
    return mode != Mode::TimeAttack && mode != Mode::AutoLapRails && mode != Mode::Race;
}

// Keep a loaded preview while navigating between menu pages. Only a different
// car invalidates its model and VDP1 texture tail.
constexpr bool ShouldReleaseCarPreview(MenuScreen previousPage, MenuScreen page,
                                       size_t previousCar, size_t car)
{
    return previousPage == MenuScreen::Car && page == MenuScreen::Car &&
           previousCar != car;
}

constexpr bool ShouldOpenCarPreview(MenuScreen previousPage, MenuScreen page,
                                    size_t previousCar, size_t car, bool available)
{
    return page == MenuScreen::Car && !available &&
           (previousPage != MenuScreen::Car || previousCar != car);
}

struct Selection
{
    const ModeEntry* mode = &kModes[0];
    const TrackEntry* track = &kTracks[0];
    const CarEntry* car = &kCars[0];
};

struct State
{
    MenuScreen page = MenuScreen::Mode;
    // During Time Attack development, make its timing HUD the initial choice.
    // Free Drive remains one directional step away in the menu.
    size_t modeIndex = 1u;
    size_t trackIndex = 0u;
    size_t carIndex = 0u;
};

inline Selection Selected(const State& state)
{
    return {&kModes[state.modeIndex], &kTracks[state.trackIndex], &kCars[state.carIndex]};
}

inline bool SelectionAvailable(const State& state)
{
    return kModes[state.modeIndex].available &&
           kTracks[state.trackIndex].available &&
           kCars[state.carIndex].available;
}

template <typename Entry>
inline size_t NextAvailable(const Entry* entries, size_t count, size_t current, int direction)
{
    if (!entries || count == 0u || current >= count) return current;
    for (size_t tried = 0u; tried < count; ++tried)
    {
        current = (direction < 0) ? (current + count - 1u) % count : (current + 1u) % count;
        if (entries[current].available) return current;
    }
    return current;
}

inline size_t StepAvailable(size_t current, int direction, MenuScreen page)
{
    return (page == MenuScreen::Mode) ? NextAvailable(kModes, ModeCount(), current, direction) :
           (page == MenuScreen::Track) ? NextAvailable(kTracks, TrackCount(), current, direction) :
                                   NextAvailable(kCars, CarCount(), current, direction);
}

inline Action Apply(State& state, Input input)
{
    switch (input)
    {
    case Input::Previous:
    case Input::Next:
    {
        if (state.page == MenuScreen::Confirm) return Action::None;
        const int direction = (input == Input::Previous) ? -1 : 1;
        size_t* index = (state.page == MenuScreen::Mode) ? &state.modeIndex :
                        (state.page == MenuScreen::Track) ? &state.trackIndex : &state.carIndex;
        const size_t next = StepAvailable(*index, direction, state.page);
        if (next == *index) return Action::None;
        *index = next;
        return Action::Redraw;
    }
    case Input::Accept:
        if (state.page == MenuScreen::Confirm)
        {
            return SelectionAvailable(state) ? Action::Launch : Action::None;
        }
        state.page = static_cast<MenuScreen>(static_cast<uint8_t>(state.page) + 1u);
        return Action::Redraw;
    case Input::Back:
        if (state.page == MenuScreen::Mode) return Action::None;
        state.page = static_cast<MenuScreen>(static_cast<uint8_t>(state.page) - 1u);
        return Action::Redraw;
    default:
        return Action::None;
    }
}
} // namespace GameMenu
