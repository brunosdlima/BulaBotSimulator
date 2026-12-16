#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#define NOMINMAX
#include <Windows.h>

#include "../src/Bula_bot_parts.h"

namespace {
    constexpr float tolerance = 0.02f;
    constexpr auto sceneWindowTimeout = std::chrono::seconds(15);
    int failures = 0;
    struct Coordinate {
        float x;
        float y;
    };

    void expect(bool condition, const std::string& message) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << message << '\n';
        }
    }

    bool launchSceneForVisualCheck() {
        std::array<wchar_t, 32768> testExecutablePath{};
        const DWORD pathLength = GetModuleFileNameW(
            nullptr, testExecutablePath.data(),
            static_cast<DWORD>(testExecutablePath.size()));
        if (pathLength == 0 || pathLength >= testExecutablePath.size()) {
            std::cerr << "FAIL: could not determine the smoke-test executable path.\n";
            return false;
        }

        const std::filesystem::path testExecutable(testExecutablePath.data());
        const std::filesystem::path sceneExecutable =
            testExecutable.parent_path() / L"BulaBot.exe";
        const std::filesystem::path workingDirectory =
            testExecutable.parent_path().parent_path();

        STARTUPINFOW startupInfo{};
        startupInfo.cb = sizeof(startupInfo);
        PROCESS_INFORMATION processInfo{};
        if (!CreateProcessW(sceneExecutable.c_str(), nullptr, nullptr, nullptr,
            FALSE, 0, nullptr, workingDirectory.c_str(), &startupInfo, &processInfo)) {
            std::cerr << "FAIL: could not launch BulaBot.exe (Windows error "
                << GetLastError() << ").\n";
            return false;
        }

        CloseHandle(processInfo.hThread);
        const auto deadline = std::chrono::steady_clock::now() + sceneWindowTimeout;
        bool windowFound = false;
        while (std::chrono::steady_clock::now() < deadline) {
            const HWND sceneWindow = FindWindowW(nullptr, L"Bula Bot Scene");
            if (sceneWindow != nullptr) {
                DWORD windowProcessId = 0;
                GetWindowThreadProcessId(sceneWindow, &windowProcessId);
                if (windowProcessId == processInfo.dwProcessId) {
                    windowFound = true;
                    break;
                }
            }
            if (WaitForSingleObject(processInfo.hProcess, 100) == WAIT_OBJECT_0) {
                std::cerr << "FAIL: BulaBot.exe exited before its scene window appeared.\n";
                CloseHandle(processInfo.hProcess);
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        CloseHandle(processInfo.hProcess);
        if (!windowFound) {
            std::cerr << "FAIL: BulaBot.exe did not open its scene window within "
                << sceneWindowTimeout.count() << " seconds.\n";
            return false;
        }

        std::cout << "Bula Bot Scene is running for visual inspection while smoke tests execute.\n";
        return true;
    }

    void expectNear(float actual, float expected, const std::string& message) {
        if (!std::isfinite(actual) || std::fabs(actual - expected) > tolerance) {
            ++failures;
            std::cerr << "FAIL: " << message << " (expected " << expected
                << ", got " << actual << ")\n";
        }
    }

    void reportScenario(const std::string& scenario, int failuresBefore) {
        std::cout << (failures == failuresBefore ? "PASS: " : "FAILED: ")
            << scenario << '\n';
    }

    std::array<float, 20> armCoordinates(const Robot_arm& arm) {
        std::array<float, 20> coordinates{};
        arm.update_arm_points(coordinates.data());
        return coordinates;
    }

    std::array<Coordinate, 4> boxCoordinates(Box& box) {
        const char vertices[] = { 'a', 'b', 'c', 'd' };
        std::array<Coordinate, 4> coordinates{};
        for (std::size_t i = 0; i < coordinates.size(); ++i) {
            const Point* point = box.box_get_point(vertices[i]);
            coordinates[i] = { point->get_point_x(), point->get_point_y() };
        }
        return coordinates;
    }

    void expectFiniteArm(const Robot_arm& arm, const std::string& scenario) {
        for (float coordinate : armCoordinates(arm)) {
            expect(std::isfinite(coordinate), scenario + ": robot coordinate is not finite");
        }
    }

    void expectMirroredArm(const std::array<float, 20>& before, Robot_arm& arm,
        float baseX, const std::string& scenario) {
        const auto after = armCoordinates(arm);
        for (std::size_t i = 0; i < after.size(); i += 2) {
            expectNear(after[i], 2.0f * baseX - before[i],
                scenario + ": point " + std::to_string(i / 2 + 1) +
                " X coordinate did not mirror");
            expectNear(after[i + 1], before[i + 1],
                scenario + ": robot Y coordinate changed while mirroring");
        }
    }

    void expectSameArm(const std::array<float, 20>& expected, Robot_arm& arm,
        const std::string& scenario) {
        const auto actual = armCoordinates(arm);
        for (std::size_t i = 0; i < actual.size(); ++i) {
            expectNear(actual[i], expected[i],
                scenario + ": robot coordinate changed after mirroring twice");
        }
    }

    void expectBoxTranslation(const std::array<Coordinate, 4>& before, Box& box,
        float deltaX, float deltaY, const std::string& scenario) {
        const auto after = boxCoordinates(box);
        for (std::size_t i = 0; i < after.size(); ++i) {
            expectNear(after[i].x, before[i].x + deltaX,
                scenario + ": box X coordinate did not follow the grip");
            expectNear(after[i].y, before[i].y + deltaY,
                scenario + ": box Y coordinate did not follow the grip");
        }
    }

    bool gripIsInsideBox(const std::array<float, 20>& arm, Box& box) {
        float minX = box.box_get_point('a')->get_point_x();
        float maxX = box.box_get_point('a')->get_point_x();
        float minY = box.box_get_point('a')->get_point_y();
        float maxY = box.box_get_point('a')->get_point_y();
        for (char vertex : { 'b', 'c', 'd' }) {
            const Point* point = box.box_get_point(vertex);
            minX = std::min(minX, point->get_point_x());
            maxX = std::max(maxX, point->get_point_x());
            minY = std::min(minY, point->get_point_y());
            maxY = std::max(maxY, point->get_point_y());
        }
        const float gripX = arm[18];
        const float gripY = arm[19];
        return gripX > minX && gripX < maxX && gripY > minY && gripY < maxY;
    }

    void runSmokeTests() {
        Robot_arm arm;
        arm.set_robot_init_position(35.0f, 45.763f);
        arm.set_robot_origin(35.0f * 2.38f, (45.763f + 0.237f) * 2.38f);
        expect(arm.set_robot_arm_points(2.35f, 3.35f, false),
            "initial robot pose should be valid");

        int scenarioFailures = failures;
        const auto initialPose = armCoordinates(arm);
        arm.change_robot_mirror_status();
        expect(arm.mirror_status(), "robot should mirror from its initial pose");
        expectMirroredArm(initialPose, arm, initialPose[0],
            "mirroring the robot from its initial pose");
        arm.change_robot_mirror_status();
        expect(!arm.mirror_status(), "robot should return to normal orientation");
        expectSameArm(initialPose, arm, "mirroring the robot back to normal");
        reportScenario("mirroring and restoring the robot before movement",
            scenarioFailures);

        scenarioFailures = failures;
        auto beforeMove = armCoordinates(arm);
        expect(arm.mov_robot_arm_by_servos(0.01f, 0.0f, false),
            "robot should accept a small servo movement");
        expectFiniteArm(arm, "moving an unmirrored robot");
        expect(std::fabs(armCoordinates(arm)[18] - beforeMove[18]) > tolerance ||
            std::fabs(armCoordinates(arm)[19] - beforeMove[19]) > tolerance,
            "moving an unmirrored robot should move its grip");
        reportScenario("moving the unmirrored robot", scenarioFailures);

        scenarioFailures = failures;
        const auto beforeMirror = armCoordinates(arm);
        const float baseX = beforeMirror[0];
        arm.change_robot_mirror_status();
        expect(arm.mirror_status(), "robot should enter mirrored orientation");
        expectMirroredArm(beforeMirror, arm, baseX, "mirroring after movement");
        reportScenario("mirroring the robot after moving it", scenarioFailures);

        scenarioFailures = failures;
        beforeMove = armCoordinates(arm);
        expect(arm.mov_robot_arm_by_servos(0.01f, 0.0f, false),
            "mirrored robot should accept a small servo movement");
        expectFiniteArm(arm, "moving a mirrored robot");
        expect(std::fabs(armCoordinates(arm)[18] - beforeMove[18]) > tolerance ||
            std::fabs(armCoordinates(arm)[19] - beforeMove[19]) > tolerance,
            "moving a mirrored robot should move its grip");
        reportScenario("moving the robot after mirroring it", scenarioFailures);

        scenarioFailures = failures;
        arm.change_grip_status();
        expect(arm.grip_status(), "grip should open before the box is positioned");
        const auto openGrip = armCoordinates(arm);

        constexpr float boxSize = 40.0f;
        Box box(0.0f, boxSize, boxSize);
        const float boxLeft = openGrip[18] - boxSize / 2.0f;
        const float boxBottom = openGrip[19] - boxSize / 2.0f;
        box.box_set_point('a', boxLeft, boxBottom);
        box.box_set_point('b', boxLeft + boxSize, boxBottom);
        box.box_set_point('c', boxLeft, boxBottom + boxSize);
        box.box_set_point('d', boxLeft + boxSize, boxBottom + boxSize);

        arm.change_grip_status();
        expect(!arm.grip_status(), "grip should close to catch the box");
        expect(box.cube_hold_status() == 1, "closing the grip should attach the box");
        expect(gripIsInsideBox(armCoordinates(arm), box),
            "grip should be inside the box when it is caught");
        reportScenario("catching a box with the mirrored robot", scenarioFailures);

        scenarioFailures = failures;
        auto boxBeforeMove = boxCoordinates(box);
        beforeMove = armCoordinates(arm);
        arm.mov_robot_arm_by_servos(0.01f, 0.0f, false);
        auto afterMove = armCoordinates(arm);
        expectFiniteArm(arm, "moving a mirrored robot while holding a box");
        expectBoxTranslation(boxBeforeMove, box,
            afterMove[18] - beforeMove[18], afterMove[19] - beforeMove[19],
            "moving a mirrored robot while holding a box");
        reportScenario("moving the mirrored robot while holding a box", scenarioFailures);

        scenarioFailures = failures;
        const auto armBeforeMirrorWithBox = armCoordinates(arm);
        const auto boxBeforeMirror = boxCoordinates(box);
        const float mirrorBaseX = armBeforeMirrorWithBox[0];
        const float expectedBoxShiftX = 2.0f *
            (mirrorBaseX - boxBeforeMirror[0].x - boxSize / 2.0f);
        arm.change_robot_mirror_status();
        expect(!arm.mirror_status(), "robot should leave mirrored orientation");
        expectMirroredArm(armBeforeMirrorWithBox, arm, mirrorBaseX,
            "mirroring the robot while holding a box");
        expectBoxTranslation(boxBeforeMirror, box, expectedBoxShiftX, 0.0f,
            "mirroring the robot while holding a box");
        reportScenario("mirroring the robot while holding a box", scenarioFailures);

        scenarioFailures = failures;
        boxBeforeMove = boxCoordinates(box);
        beforeMove = armCoordinates(arm);
        arm.mov_robot_arm_by_servos(0.01f, 0.0f, false);
        afterMove = armCoordinates(arm);
        expectBoxTranslation(boxBeforeMove, box,
            afterMove[18] - beforeMove[18], afterMove[19] - beforeMove[19],
            "moving the unmirrored robot while holding a box");
        reportScenario("moving the unmirrored robot while holding a box", scenarioFailures);

        scenarioFailures = failures;
        const auto armBeforeSecondMirror = armCoordinates(arm);
        const auto boxBeforeSecondMirror = boxCoordinates(box);
        const float secondMirrorBaseX = armBeforeSecondMirror[0];
        const float secondBoxShiftX = 2.0f *
            (secondMirrorBaseX - boxBeforeSecondMirror[0].x - boxSize / 2.0f);
        arm.change_robot_mirror_status();
        expect(arm.mirror_status(), "robot should mirror again while holding a box");
        expectMirroredArm(armBeforeSecondMirror, arm, secondMirrorBaseX,
            "mirroring the robot back while holding a box");
        expectBoxTranslation(boxBeforeSecondMirror, box, secondBoxShiftX, 0.0f,
            "mirroring the robot back while holding a box");
        reportScenario("mirroring the robot back while holding a box", scenarioFailures);

        scenarioFailures = failures;
        arm.change_grip_status();
        expect(arm.grip_status(), "grip should open to release the box");
        expect(box.cube_hold_status() == 0, "opening the grip should detach the box");
        float lowestY = boxCoordinates(box)[0].y;
        for (const Coordinate point : boxCoordinates(box)) {
            lowestY = std::min(lowestY, point.y);
        }
        expectNear(lowestY, 0.0f, "released box should rest on the ground");
        reportScenario("releasing the box while mirrored", scenarioFailures);

        scenarioFailures = failures;
        const auto releasedBox = boxCoordinates(box);
        const float targetX = (releasedBox[0].x + releasedBox[1].x) / 2.0f;
        const float targetY = (releasedBox[0].y + releasedBox[2].y) / 2.0f;
        arm.search_point_robot_arm(arm, targetX, targetY, 2.0f);
        const float searchedM1 = arm.robot_arm_get_searched_angle('1');
        const float searchedM2 = arm.robot_arm_get_searched_angle('2');
        expect(searchedM2 != 0.0f, "released box should be reachable for a second catch");
        arm.mov_robot_arm_by_servos(
            searchedM1 - arm.robot_arm_get_angle('1'),
            searchedM2 - arm.robot_arm_get_angle('2'), false);
        expect(gripIsInsideBox(armCoordinates(arm), box),
            "mirrored robot should reach the released box before catching it again");
        arm.change_grip_status();
        expect(!arm.grip_status(), "grip should close to catch the released box again");
        expect(box.cube_hold_status() == 1,
            "mirrored grip should catch a previously released box");
        reportScenario("moving to and catching the released box again while mirrored",
            scenarioFailures);
    }
}

int main() {
    expect(launchSceneForVisualCheck(),
        "Bula Bot Scene should launch and remain open during the smoke tests");
    runSmokeTests();
    if (failures == 0) {
        std::cout << "All robot-arm smoke tests passed.\n";
        return 0;
    }
    std::cerr << failures << " smoke-test assertion(s) failed.\n";
    return 1;
}
