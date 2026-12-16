# BulaBotSimulator
This folder contains a simulator of a robotic arm.
A video for the simulation illustrating how it works is available in the main folder.

The software was developed in Visual Studio with C++ and openGL.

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
Abstract the Robot arm to place more than one robot on the screen. (TAB will change the current robot arm)
Hold box algorithm needs some change to pick the box while it is angled.
This algorithm will be linked to the eletronic repository (https://github.com/brunosdlima/Eletronics/tree/main/Servo)

## Robot-arm smoke tests

The smoke-test project exercises the `Robot_arm` and `Box` model APIs directly; it does not automate keyboard input or verify OpenGL rendering. It covers robot movement and mirroring, box attachment, movement while carrying a box, release, and catching the released box again, checking the arm and box coordinates throughout. Building the smoke-test project also builds `BulaBot`.

Build `RobotArmSmokeTests` in Visual Studio using an x64 configuration, then run `x64\Debug\RobotArmSmokeTests.exe` (or the matching x64 configuration output). The test runner opens the Bula Bot Scene window and runs the model smoke tests while it remains open; close the scene window when finished. The solution is x64-only because the bundled GLFW library is x64. The test project is also included in `BulaBot.sln`.
