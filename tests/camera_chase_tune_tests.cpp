#include <iostream>

#include "camera_chase_tune.hpp"

namespace
{
int failures = 0;

#define EXPECT_TRUE(expr) do { if (!(expr)) { \
    std::cerr << __LINE__ << ": expected " #expr "\n"; ++failures; } } while (0)

void TestTouringCarStartIsLowerAndCloser()
{
    // Lifted chase eye is about -72. +40 height units (Y-down) lands near -32.
    const ChaseTune::Eye eye = ChaseTune::Place(0, -72, -120, 40);
    EXPECT_TRUE(eye.x == 0);
    EXPECT_TRUE(eye.y == -32);
    EXPECT_TRUE(eye.z == -120);
}

void TestDistanceAndLateralClamps()
{
    const ChaseTune::Eye close = ChaseTune::Place(100, -72, -20, 0);
    EXPECT_TRUE(close.x == 80);
    EXPECT_TRUE(close.z == -48);
    const ChaseTune::Eye far = ChaseTune::Place(-100, -10, -900, 0);
    EXPECT_TRUE(far.x == -80);
    EXPECT_TRUE(far.y == -10);
    EXPECT_TRUE(far.z == -400);
}

void TestAbsYaw()
{
    EXPECT_TRUE(ChaseTune::AbsYawDeg(0) == 0);
    EXPECT_TRUE(ChaseTune::AbsYawDeg(360) == 0);
    EXPECT_TRUE(ChaseTune::AbsYawDeg(-90) == 90);
    EXPECT_TRUE(ChaseTune::AbsYawDeg(270) == 90);
}

void TestGradeEyeFollowsBothSigns()
{
    EXPECT_TRUE(ChaseTune::CosX100(0) == 100);
    EXPECT_TRUE(ChaseTune::CosX100(60) == 50);
    EXPECT_TRUE(ChaseTune::CosX100(90) == 0);
    EXPECT_TRUE(ChaseTune::CosX100(180) == -100);
    EXPECT_TRUE(ChaseTune::AlongBehindUnits(0, -256, 0) == 256);
    EXPECT_TRUE(ChaseTune::AlongBehindUnits(-2, -256, 90) == -2);
    // tan*100 = 20, 256 behind. Decline rises 5/2. Climb drops only 3/4.
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(20, 256) == -127);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(-20, 256) == 38);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(3, 256) == 0);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(-3, 256) == 0);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(1, 256) == 0);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(20, 0) == 0);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(100, 560) == -160);
}

void TestBumpDoesNotKickAndSlopeHolds()
{
    ChaseTune::GradeDamper bump{};
    for (int i = 0; i < 4; ++i)
        bump = ChaseTune::StepGradeDamper(bump, 40);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(
        ChaseTune::CameraGradeTanX100(bump), 268) == 0);
    for (int i = 0; i < 4; ++i)
        bump = ChaseTune::StepGradeDamper(bump, 0);
    EXPECT_TRUE(bump.tanX100 == 0);
    EXPECT_TRUE(ChaseTune::CameraGradeTanX100(bump) == 0);

    ChaseTune::GradeDamper decline{};
    for (int i = 0; i < 20; ++i)
        decline = ChaseTune::StepGradeDamper(decline, 10);
    EXPECT_TRUE(ChaseTune::CameraGradeTanX100(decline) >= 8);

    ChaseTune::GradeDamper climb{};
    for (int i = 0; i < 6; ++i)
        climb = ChaseTune::StepGradeDamper(climb, -10);
    EXPECT_TRUE(ChaseTune::GradeEyeDeltaY(
        ChaseTune::CameraGradeTanX100(climb), 268) == 0);
    for (int i = 0; i < 14; ++i)
        climb = ChaseTune::StepGradeDamper(climb, -10);
    EXPECT_TRUE(ChaseTune::CameraGradeTanX100(climb) <= -8);
}

void TestEyeSlewReachesSlopeAndLimitsASpike()
{
    EXPECT_TRUE(ChaseTune::SlewToward(0, -40, 2) == -2);
    int32_t eye = 0;
    for (int i = 0; i < 30; ++i)
        eye = ChaseTune::SlewToward(eye, -40, 2);
    EXPECT_TRUE(eye == -40);
    eye = 0;
    for (int i = 0; i < 3; ++i)
        eye = ChaseTune::SlewToward(eye, 50, 2);
    EXPECT_TRUE(eye == 6);
}
} // namespace

int main()
{
    TestTouringCarStartIsLowerAndCloser();
    TestDistanceAndLateralClamps();
    TestAbsYaw();
    TestGradeEyeFollowsBothSigns();
    TestBumpDoesNotKickAndSlopeHolds();
    TestEyeSlewReachesSlopeAndLimitsASpike();
    if (failures != 0)
    {
        std::cerr << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "camera_chase_tune_tests ok\n";
    return 0;
}
