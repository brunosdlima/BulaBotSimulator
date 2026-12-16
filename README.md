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

To learn opengl and c++ I truly recomend The Cherno youtube chanel. This code was based on what I earnt from it..
https://www.youtube.com/channel/UCQ-W1KE9EYfdxhL6S4twUNw

Future works:
Abstract the Robot arm to pace more than one robot on the screen. (TAB will change the current robot arm)
Hold box algorithm needs some change to pick the box while it is angled.
This algorithm will be linked to the eletronic repository (https://github.com/brunosdlima/Eletronics/tree/main/Servo)
