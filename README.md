# BulaBotSimulator
This folder contains a simulator of a robotic arm.
A video for the simulation illustrating how it works is available in the main folder.

The software was developed in Visual Studio with C++ and openGL.

## Build and run in Visual Studio Code

Open this folder in VS Code, then choose **Terminal > New Terminal**. In the PowerShell terminal, run:

```powershell
Set-Location 'C:\Users\bruno\Downloads\BulaBotSimulator-d7ddaae61a7e8e8ff483be7718ee237fd929d6e5'

& 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe' `
  .\BulaBot.sln /m /t:Build /p:Configuration=Debug /p:Platform=x64

if ($LASTEXITCODE -eq 0) {
    Start-Process .\x64\Debug\BulaBot.exe -WorkingDirectory (Get-Location).Path
}
```

The executable is created at `x64\Debug\BulaBot.exe`. Run it with the project folder as its working directory so it can find the scene assets. The MSBuild path above is specific to the Visual Studio installation on this machine; adjust it if Visual Studio is installed elsewhere.

Hold Shift left and press arrow keys to move the robot.
Press Crtl to open/close the grip.
Press Alt left to mirror the robot.
Hold Alt right and arrow keys to tilt the robot.
Press the Shift left and click on the screen to move the Robots grip to that location.
Click and hold the middle mouse button and slide to control the zoom.
Click and hold the right mouse button and slide the middle button to move the camera.

## Smoke tests

Build the solution and run `x64\Debug\SmokeTests.exe` from the repository root.

When the runner starts, choose whether to run all test cases or selected test cases:

```text
1 - Run all test cases
2 - Run selected test cases
```

Selected tests accept comma-separated numbers, ranges, or both:

```text
1,4,5
3-7
1,2,3,5-7
```

Available tests:

1. `move-arm-right`
2. `move-arm-left`
3. `move-arm-up`
4. `move-arm-down`
5. `mirror`
6. `tilt-right`
7. `tilt-left`
8. `mirror-then-tilt`
9. `tilt-then-mirror`
10. `grip-toggle`

Before each test starts, the Bula Bot Scene window displays the test name for three seconds. The runner then performs the test actions and captures a screenshot in `test-results`.

After each test, enter feedback in the terminal. Press Enter without text to record `Test is passed`. A non-empty feedback entry is saved below the test name in `FeedBack_SmokeTests.md`. If the test already has comments and the feedback is `Test is passed`, the passed status is not added. The feedback file and terminal are updated automatically before the next test starts.

The runner saves its combined output to `test-results\SmokeTests.last-run.txt`. On the first run, it creates `test-results\SmokeTests.baseline.txt`; later runs compare the current output with that baseline.

To learn opengl and c++ I truly recomend The Cherno youtube chanel. This code was based on what I earnt from it..
https://www.youtube.com/channel/UCQ-W1KE9EYfdxhL6S4twUNw

Future works:
Abstract the Robot arm to pace more than one robot on the screen. (TAB will change the current robot arm)
Hold box algorithm needs some change to pick the box while it is angled.
This algorithm will be linked to the eletronic repository (https://github.com/brunosdlima/Eletronics/tree/main/Servo)
