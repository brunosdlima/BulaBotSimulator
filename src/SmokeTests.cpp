#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>

namespace fs = std::filesystem;

struct Scenario {
    std::string name;
};

static void SendKey(WORD virtualKey, bool down) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = virtualKey;
    if (!down) input.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}

static void CloseBulaBotWindow(HWND window) {
    if (window) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        Sleep(300);
    }
}

static void ClearSmokeConsole() {
    HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    if (console == INVALID_HANDLE_VALUE) return;

    CONSOLE_SCREEN_BUFFER_INFO screen{};
    if (!GetConsoleScreenBufferInfo(console, &screen)) return;

    const DWORD cellCount = static_cast<DWORD>(screen.dwSize.X) * static_cast<DWORD>(screen.dwSize.Y);
    DWORD written = 0;
    COORD origin{0, 0};
    FillConsoleOutputCharacterW(console, L' ', cellCount, origin, &written);
    FillConsoleOutputAttribute(console, screen.wAttributes, cellCount, origin, &written);
    SetConsoleCursorPosition(console, origin);
}

static void PressKey(WORD virtualKey, int holdMilliseconds = 80) {
    SendKey(virtualKey, true);
    Sleep(holdMilliseconds);
    SendKey(virtualKey, false);
    Sleep(120);
}

static void HoldCombo(WORD modifier, WORD key, int milliseconds) {
    SendKey(modifier, true);
    SendKey(key, true);
    Sleep(milliseconds);
    SendKey(key, false);
    SendKey(modifier, false);
    Sleep(180);
}

static void PressCombo(WORD modifier, WORD key) {
    SendKey(modifier, true);
    PressKey(key, 180);
    SendKey(modifier, false);
    Sleep(180);
}

static fs::path ResolveExecutableDirectory() {
    wchar_t modulePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
    fs::path executableDirectory = fs::path(modulePath).parent_path();

    const fs::path sameDirectory = executableDirectory / L"BulaBot.exe";
    if (fs::exists(sameDirectory)) return executableDirectory;

    const fs::path repoFallback = executableDirectory.parent_path().parent_path();
    if (fs::exists(repoFallback / L"x64" / L"Debug" / L"BulaBot.exe")) {
        return repoFallback / L"x64" / L"Debug";
    }
    return executableDirectory;
}

static HWND FindBulaBotWindow() {
    for (int attempt = 0; attempt < 100; ++attempt) {
        HWND window = FindWindowW(nullptr, L"Bula Bot Scene");
        if (window) return window;
        Sleep(50);
    }
    return nullptr;
}

static bool CaptureWindow(HWND window, const fs::path& outputPath) {
    if (!window) return false;

    RECT rectangle{};
    if (!GetWindowRect(window, &rectangle)) return false;
    const int width = rectangle.right - rectangle.left;
    const int height = rectangle.bottom - rectangle.top;
    if (width <= 0 || height <= 0) return false;

    HDC windowDc = GetDC(window);
    HDC memoryDc = CreateCompatibleDC(windowDc);
    HBITMAP bitmap = CreateCompatibleBitmap(windowDc, width, height);
    HGDIOBJ previous = SelectObject(memoryDc, bitmap);

    if (!PrintWindow(window, memoryDc, PW_RENDERFULLCONTENT)) {
        SelectObject(memoryDc, previous);
        DeleteObject(bitmap);
        DeleteDC(memoryDc);
        ReleaseDC(window, windowDc);
        return false;
    }

    BITMAP bitmapInfo{};
    GetObject(bitmap, sizeof(bitmapInfo), &bitmapInfo);

    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = width;
    header.biHeight = height;
    header.biPlanes = 1;
    header.biBitCount = 24;
    header.biCompression = BI_RGB;
    header.biSizeImage = ((width * 3 + 3) & ~3) * height;

    std::vector<unsigned char> pixels(static_cast<size_t>(header.biSizeImage));
    GetDIBits(memoryDc, bitmap, 0, height, pixels.data(),
              reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS);

    BITMAPFILEHEADER fileHeader{};
    fileHeader.bfType = 0x4D42;
    fileHeader.bfOffBits = sizeof(fileHeader) + sizeof(header);
    fileHeader.bfSize = fileHeader.bfOffBits + header.biSizeImage;

    std::ofstream file(outputPath, std::ios::binary);
    if (!file) {
        SelectObject(memoryDc, previous);
        DeleteObject(bitmap);
        DeleteDC(memoryDc);
        ReleaseDC(window, windowDc);
        return false;
    }

    file.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    file.write(reinterpret_cast<const char*>(pixels.data()),
               static_cast<std::streamsize>(pixels.size()));

    SelectObject(memoryDc, previous);
    DeleteObject(bitmap);
    DeleteDC(memoryDc);
    ReleaseDC(window, windowDc);
    return true;
}

static std::string ReadPipe(HANDLE pipe) {
    std::string result;
    char buffer[4096];
    DWORD available = 0;
    while (PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) && available > 0) {
        DWORD read = 0;
        if (!ReadFile(pipe, buffer, sizeof(buffer) - 1, &read, nullptr) || read == 0) break;
        buffer[read] = '\0';
        result.append(buffer, read);
    }
    return result;
}

static std::string NormalizeSmokeOutput(const std::string& output) {
    std::istringstream input(output);
    std::ostringstream normalized;
    std::string line;
    while (std::getline(input, line)) {
        if (line.find("Robots :") != std::string::npos) continue;
        normalized << line << '\n';
    }
    return normalized.str();
}

static std::string Trim(const std::string& value) {
    const size_t begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return {};
    const size_t end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

static bool ParseScenarioSelection(const std::string& selection,
                                   size_t scenarioCount,
                                   std::set<size_t>& selected) {
    selected.clear();
    if (Trim(selection).empty()) return false;

    std::istringstream groups(selection);
    std::string group;
    while (std::getline(groups, group, ',')) {
        group = Trim(group);
        if (group.empty()) return false;

        const size_t dash = group.find('-');
        if (dash == std::string::npos) {
            for (char character : group) {
                if (character < '0' || character > '9') return false;
            }
            size_t number = 0;
            for (char character : group) {
                number = number * 10 + static_cast<size_t>(character - '0');
            }
            if (number == 0 || number > scenarioCount) return false;
            selected.insert(number);
        }
        else {
            if (dash == 0 || dash == group.size() - 1) return false;
            const std::string firstText = Trim(group.substr(0, dash));
            const std::string lastText = Trim(group.substr(dash + 1));
            if (firstText.empty() || lastText.empty()) return false;

            size_t first = 0;
            size_t last = 0;
            for (char character : firstText) {
                if (character < '0' || character > '9') return false;
                first = first * 10 + static_cast<size_t>(character - '0');
            }
            for (char character : lastText) {
                if (character < '0' || character > '9') return false;
                last = last * 10 + static_cast<size_t>(character - '0');
            }
            if (first == 0 || last < first ||
                first > scenarioCount || last > scenarioCount) return false;

            for (size_t number = first; number <= last; ++number) {
                selected.insert(number);
            }
        }
    }
    return !selected.empty();
}

static std::string CleanFeedbackSection(const std::string& section) {
    std::istringstream sectionLines(section);
    std::string line;
    std::vector<std::string> cleanedLines;

    while (std::getline(sectionLines, line)) {
        line = Trim(line);
        if (line.empty()) continue;
        if (line.find("- Feedback:") == 0) {
            const size_t embeddedTime = line.find("- Time:");
            if (embeddedTime != std::string::npos) {
                const std::string feedbackLine = Trim(line.substr(0, embeddedTime));
                if (!feedbackLine.empty()) cleanedLines.push_back(feedbackLine);
                cleanedLines.push_back(Trim(line.substr(embeddedTime)));
                continue;
            }
        }
        if (line.find("- Feedback: Test is passed") == 0) {
            if (!cleanedLines.empty() && cleanedLines.back().find("- Time: ") == 0) cleanedLines.pop_back();
            continue;
        }
        cleanedLines.push_back(line);
    }

    std::ostringstream cleanedSection;
    for (size_t i = 0; i < cleanedLines.size(); ++i) {
        cleanedSection << cleanedLines[i];
        if (i + 1 < cleanedLines.size()) cleanedSection << "\n";
    }
    return cleanedSection.str();
}

static void SaveSmokeFeedback(const fs::path& feedbackPath,
                              const std::string& name,
                              const std::string& feedback) {
    std::ifstream existingFile(feedbackPath);
    std::string preamble;
    std::vector<std::string> headings;
    std::vector<std::string> sections;
    std::map<std::string, size_t> headingIndexes;
    size_t currentSection = static_cast<size_t>(-1);
    std::string line;

    while (existingFile && std::getline(existingFile, line)) {
        if (line.rfind("## ", 0) == 0) {
            auto found = headingIndexes.find(line);
            if (found == headingIndexes.end()) {
                headingIndexes[line] = headings.size();
                headings.push_back(line);
                sections.push_back(std::string());
            }
            currentSection = headingIndexes[line];
            continue;
        }

        if (currentSection == static_cast<size_t>(-1)) {
            preamble += line + "\n";
        }
        else {
            if (!line.empty()) {
                sections[currentSection] += line + "\n";
            }
        }
    }

    for (size_t i = 0; i < sections.size(); ++i) {
        sections[i] = CleanFeedbackSection(sections[i]);
    }

    std::time_t now = std::time(nullptr);
    std::tm localTime{};
    localtime_s(&localTime, &now);
    std::ostringstream timeText;
    timeText << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");

    const std::string heading = "## " + name;
    auto found = headingIndexes.find(heading);
    if (found == headingIndexes.end()) {
        headingIndexes[heading] = headings.size();
        headings.push_back(heading);
        sections.push_back(std::string());
    }
    size_t newSection = headingIndexes[heading];
    const std::string newFeedback = Trim(feedback);
    sections[newSection] = CleanFeedbackSection(sections[newSection]);

    if (newFeedback.empty()) {
        if (sections[newSection].empty()) {
            sections[newSection] = "- Time: " + timeText.str() + "\n";
            sections[newSection] += "- Feedback: Test is passed\n";
        }
    }
    else {
        if (!sections[newSection].empty()) sections[newSection] += "\n\n";
        sections[newSection] += "- Time: " + timeText.str() + "\n";
        sections[newSection] += "- Feedback: " + newFeedback + "\n";
    }

    std::ofstream feedbackFile(feedbackPath, std::ios::trunc);
    if (!feedbackFile) return;

    while (!preamble.empty() && (preamble.back() == '\n' || preamble.back() == '\r')) {
        preamble.pop_back();
    }
    feedbackFile << preamble << "\n\n";
    for (size_t i = 0; i < headings.size(); ++i) {
        if (Trim(sections[i]).empty()) continue;
        feedbackFile << headings[i] << "\n\n";
        if (!sections[i].empty()) {
            feedbackFile << sections[i];
        }
        if (i + 1 < headings.size()) {
            feedbackFile << "\n\n\n\n";
        }
    }
}

static std::string RunScenario(const fs::path& executableDirectory,
                               const std::string& name,
                               const std::vector< std::pair<std::string, int> >& actions,
                               const fs::path& outputDirectory,
                               const fs::path& feedbackPath) {
    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &security, 65536)) return {};

    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = nullptr;
    startup.hStdOutput = writePipe;
    startup.hStdError = writePipe;

    PROCESS_INFORMATION process{};
    const fs::path bulaBot = executableDirectory / L"BulaBot.exe";
    std::wstring commandLine = L"\"" + bulaBot.wstring() + L"\" --smoke-test=";
    commandLine += std::wstring(name.begin(), name.end());
    std::wstring mutableCommandLine = commandLine;
    std::vector<wchar_t> commandBuffer(mutableCommandLine.begin(), mutableCommandLine.end());
    commandBuffer.push_back(L'\0');

    if (!CreateProcessW(nullptr, commandBuffer.data(), nullptr, nullptr, TRUE,
                        0, nullptr, executableDirectory.c_str(), &startup, &process)) {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return {};
    }
    CloseHandle(writePipe);

    HWND window = FindBulaBotWindow();
    if (window) {
        SetForegroundWindow(window);
        Sleep(250);
        Sleep(3000);

        for (const auto& action : actions) {
            if (action.first == "shift-right") HoldCombo(VK_LSHIFT, VK_RIGHT, action.second);
            else if (action.first == "shift-left") HoldCombo(VK_LSHIFT, VK_LEFT, action.second);
            else if (action.first == "shift-up") HoldCombo(VK_LSHIFT, VK_UP, action.second);
            else if (action.first == "shift-down") HoldCombo(VK_LSHIFT, VK_DOWN, action.second);
            else if (action.first == "right-alt-right") HoldCombo(VK_RMENU, VK_RIGHT, action.second);
            else if (action.first == "right-alt-left") HoldCombo(VK_RMENU, VK_LEFT, action.second);
            else if (action.first == "left-alt-left") PressCombo(VK_LMENU, VK_LEFT);
            else if (action.first == "ctrl-left") PressCombo(VK_LCONTROL, VK_LEFT);
            else if (action.first == "mirror-toggle") PressCombo(VK_LMENU, VK_LEFT);
            Sleep(50);
        }

        PressKey(VK_RSHIFT, 300);
        Sleep(500);
        CaptureWindow(window, outputDirectory / (name + ".bmp"));

        std::cout << "Describe the feedback for " << name
                  << " (press Enter for Test is passed):" << std::endl;
        std::string feedback;
        std::getline(std::cin, feedback);

        SaveSmokeFeedback(feedbackPath, name, feedback);

        ClearSmokeConsole();
        CloseBulaBotWindow(window);
    }

    std::string debugOutput = ReadPipe(readPipe);

    TerminateProcess(process.hProcess, 0);
    WaitForSingleObject(process.hProcess, 2000);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    CloseHandle(readPipe);

    return debugOutput;
}

int main() {
    const fs::path executableDirectory = ResolveExecutableDirectory();
    const fs::path bulaBot = executableDirectory / L"BulaBot.exe";
    if (!fs::exists(bulaBot)) {
        std::cerr << "Could not find BulaBot.exe in " << executableDirectory.string() << std::endl;
        return 1;
    }

    fs::path outputDirectory = fs::current_path();
    if (!fs::exists(outputDirectory / "BulaBot.sln")) {
        outputDirectory = executableDirectory;
        for (int level = 0; level < 6; ++level) {
            if (fs::exists(outputDirectory / "BulaBot.sln")) break;
            outputDirectory = outputDirectory.parent_path();
        }
    }
    outputDirectory /= "test-results";
    fs::create_directories(outputDirectory);

    const fs::path feedbackPath = fs::path(outputDirectory.parent_path()) / "FeedBack_SmokeTests.md";
    if (!fs::exists(feedbackPath)) {
        std::ofstream feedbackFile(feedbackPath, std::ios::trunc);
        if (feedbackFile) {
            feedbackFile << "# Smoke Test Feedback\n\n";
            feedbackFile << "If `Test is passed` is written for a test, no changes should be made for that specific test.\n\n";
        }
    }

    std::vector<Scenario> scenarios = {
        {"move-arm-right"},
        {"move-arm-left"},
        {"move-arm-up"},
        {"move-arm-down"},
        {"mirror"},
        {"tilt-right"},
        {"tilt-left"},
        {"mirror-then-tilt"},
        {"tilt-then-mirror"},
        {"grip-toggle"}
    };

    std::set<size_t> selectedScenarioNumbers;
    while (true) {
        std::cout << "Smoke test selection:" << std::endl;
        std::cout << "1 - Run all test cases" << std::endl;
        std::cout << "2 - Run selected test cases" << std::endl;
        std::cout << "Choose 1 or 2: ";

        std::string menuChoice;
        std::getline(std::cin, menuChoice);
        menuChoice = Trim(menuChoice);

        if (menuChoice == "1") {
            for (size_t number = 1; number <= scenarios.size(); ++number) {
                selectedScenarioNumbers.insert(number);
            }
            ClearSmokeConsole();
            break;
        }
        if (menuChoice == "2") {
            std::cout << "\nAvailable test cases:" << std::endl;
            for (size_t number = 0; number < scenarios.size(); ++number) {
                std::cout << number + 1 << " - " << scenarios[number].name << std::endl;
            }

            while (true) {
                std::cout << "\nEnter test numbers (for example 1,4,5 or 3-7 or 1,2,3,5-7): ";
                std::string selection;
                std::getline(std::cin, selection);
                if (ParseScenarioSelection(selection, scenarios.size(), selectedScenarioNumbers)) {
                    break;
                }
                std::cout << "Invalid selection. Use comma-separated numbers and ranges, for example 1,2,3,5-7." << std::endl;
            }
            ClearSmokeConsole();
            break;
        }
        std::cout << "Invalid choice. Enter 1 or 2." << std::endl << std::endl;
    }

    std::ostringstream combined;
    for (size_t scenarioNumber : selectedScenarioNumbers) {
        const Scenario& scenario = scenarios[scenarioNumber - 1];
        std::vector< std::pair<std::string, int> > actions;
        if (scenario.name == "move-arm-right") actions.push_back({"shift-right", 700});
        else if (scenario.name == "move-arm-left") actions.push_back({"shift-left", 700});
        else if (scenario.name == "move-arm-up") actions.push_back({"shift-up", 700});
        else if (scenario.name == "move-arm-down") actions.push_back({"shift-down", 700});
        else if (scenario.name == "mirror") actions.push_back({"mirror-toggle", 0});
        else if (scenario.name == "tilt-right") actions.push_back({"right-alt-right", 700});
        else if (scenario.name == "tilt-left") actions.push_back({"right-alt-left", 700});
        else if (scenario.name == "mirror-then-tilt") {
            actions.push_back({"mirror-toggle", 0});
            actions.push_back({"right-alt-right", 500});
        }
        else if (scenario.name == "tilt-then-mirror") {
            actions.push_back({"right-alt-left", 500});
            actions.push_back({"mirror-toggle", 0});
        }
        else if (scenario.name == "grip-toggle") actions.push_back({"ctrl-left", 0});

        std::cout << "[Smoke] " << scenario.name << std::endl;
        std::string output = RunScenario(executableDirectory, scenario.name, actions, outputDirectory, feedbackPath);
        output = NormalizeSmokeOutput(output);
        combined << '[' << scenario.name << "]\n" << output << '\n';
    }

    const fs::path baseline = outputDirectory / "SmokeTests.baseline.txt";
    const fs::path lastRun = outputDirectory / "SmokeTests.last-run.txt";
    std::ofstream(lastRun) << combined.str();

    if (!fs::exists(baseline)) {
        std::ofstream(baseline) << combined.str();
        std::cout << "[Smoke] Baseline created." << std::endl;
    }
    else {
        std::ifstream baselineFile(baseline);
        std::ostringstream baselineContent;
        baselineContent << baselineFile.rdbuf();
        if (baselineContent.str() == combined.str()) {
            std::cout << "[Smoke] All scenarios match the stored baseline." << std::endl;
        }
        else {
            std::cout << "[Smoke] Baseline mismatch. Compare SmokeTests.baseline.txt and SmokeTests.last-run.txt." << std::endl;
        }
    }

    return 0;
}
