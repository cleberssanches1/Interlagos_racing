#include <cassert>

#include "game_menu_catalog.hpp"

int main()
{
    using namespace GameMenu;
    static_assert(ModeCount() == 5u, "Expected the current mode catalog");
    static_assert(TrackCount() == 1u, "Expected one current track");
    static_assert(CarCount() == 1u, "Expected one current car");

    State state{};
    assert(SelectionAvailable(state));
    assert(Selected(state).mode->id == Mode::TimeAttack);
    assert(!StartsAutoLap(Mode::FreeDrive));
    assert(!StartsAutoLap(Mode::TimeAttack));
    assert(StartsAutoLap(Mode::AutoLap));
    assert(StartsAutoLap(Mode::AutoLapRails));
    assert(StartsRailAutoLap(Mode::AutoLapRails));
    assert(!StartsRailAutoLap(Mode::AutoLap));
    assert(!StartsRailAutoLap(Mode::Race));
    assert(!StartsAutoLap(Mode::Race));
    assert(StartsFastRace(Mode::Race));
    assert(!StartsFastRace(Mode::TimeAttack));
    assert(UsesTimeAttackSession(Mode::TimeAttack));
    assert(UsesTimeAttackSession(Mode::Race));
    assert(!UsesTimeAttackSession(Mode::AutoLapRails));
    assert(AllowsAutoLapInputToggle(Mode::FreeDrive));
    assert(AllowsAutoLapInputToggle(Mode::AutoLap));
    assert(!AllowsAutoLapInputToggle(Mode::TimeAttack));
    assert(!AllowsAutoLapInputToggle(Mode::AutoLapRails));
    assert(!AllowsAutoLapInputToggle(Mode::Race));
    assert(kModes[4].available);
    assert(ShouldOpenCarPreview(MenuScreen::Track, MenuScreen::Car, 0u, 0u, false));
    assert(!ShouldReleaseCarPreview(MenuScreen::Car, MenuScreen::Track, 0u, 0u));
    assert(!ShouldOpenCarPreview(MenuScreen::Track, MenuScreen::Car, 0u, 0u, true));
    assert(!ShouldOpenCarPreview(MenuScreen::Confirm, MenuScreen::Car, 0u, 0u, true));
    assert(ShouldReleaseCarPreview(MenuScreen::Car, MenuScreen::Car, 0u, 1u));
    assert(ShouldOpenCarPreview(MenuScreen::Car, MenuScreen::Car, 0u, 1u, false));
    assert(Apply(state, Input::Next) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::AutoLap);
    assert(Apply(state, Input::Next) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::AutoLapRails);
    assert(Apply(state, Input::Next) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::Race);
    assert(Apply(state, Input::Next) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::FreeDrive);
    assert(Apply(state, Input::Previous) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::Race);
    assert(Apply(state, Input::Previous) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::AutoLapRails);
    assert(Apply(state, Input::Previous) == Action::Redraw);
    assert(Selected(state).mode->id == Mode::AutoLap);
    assert(Apply(state, Input::Accept) == Action::Redraw);
    assert(state.page == MenuScreen::Track);
    assert(Apply(state, Input::Next) == Action::None); // one available track
    assert(Apply(state, Input::Accept) == Action::Redraw);
    assert(state.page == MenuScreen::Car);
    assert(Apply(state, Input::Accept) == Action::Redraw);
    assert(state.page == MenuScreen::Confirm);
    assert(Apply(state, Input::Back) == Action::Redraw);
    assert(state.page == MenuScreen::Car);
    assert(Apply(state, Input::Accept) == Action::Redraw);
    assert(Apply(state, Input::Accept) == Action::Launch);
    const Selection selected = Selected(state);
    assert(selected.mode->id == Mode::AutoLap);
    assert(StartsAutoLap(selected.mode->id));
    assert(selected.track->startLineSegmentId == 13u);
    assert(selected.car->paths != nullptr && selected.car->pathCount > 0u);

    const ModeEntry futureModes[] = {
        {Mode::FreeDrive, "free", true},
        {Mode::TimeAttack, "time attack", false},
        {Mode::AutoLap, "auto lap", false},
        {Mode::AutoLapRails, "auto lap rails", false},
        {Mode::Race, "race", true}
    };
    assert(NextAvailable(futureModes, 5u, 0u, +1) == 4u);
    assert(NextAvailable(futureModes, 5u, 0u, -1) == 4u);
    assert(NextAvailable(futureModes, 5u, 4u, +1) == 0u);

    const TrackEntry futureTracks[] = {
        {1u, "Interlagos", "interlagos", 13u, true},
        {2u, "Another track", "another", 1u, true}
    };
    const CarEntry futureCars[] = {
        {1u, "Car 1", kCar1Paths, sizeof(kCar1Paths) / sizeof(kCar1Paths[0]),
         kCar1PreviewPaths, sizeof(kCar1PreviewPaths) / sizeof(kCar1PreviewPaths[0]), true},
        {2u, "Car 2", kCar1Paths, sizeof(kCar1Paths) / sizeof(kCar1Paths[0]),
         kCar1PreviewPaths, sizeof(kCar1PreviewPaths) / sizeof(kCar1PreviewPaths[0]), true}
    };
    assert(NextAvailable(futureTracks, 2u, 0u, +1) == 1u);
    assert(NextAvailable(futureTracks, 2u, 1u, +1) == 0u);
    assert(NextAvailable(futureCars, 2u, 0u, -1) == 1u);
    return 0;
}
