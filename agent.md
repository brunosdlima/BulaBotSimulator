# Agent instructions

- Before modifying this file, read its full contents first.
- After every code change, build `BulaBot.sln` successfully using the `Debug` configuration and `x64` platform, then launch `x64\Debug\BulaBot.exe` from the repository root.
- Verify that the simulator window opens and the robot scene is rendered. If either check cannot be completed, report that clearly instead of claiming verification.
- Never commit or push changes unless that visual verification succeeds. If verification cannot be completed or fails, leave changes uncommitted and report the limitation.

## Environment notes

- The project is in `C:\Users\bruno\Downloads\BulaBotSimulator-d7ddaae61a7e8e8ff483be7718ee237fd929d6e5`.
- In this environment, VS Code's PowerShell terminal can build the solution with `C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe`, using `/p:Configuration=Debug /p:Platform=x64`.
- Launch `x64\Debug\BulaBot.exe` with the project folder as the working directory so its relative scene assets resolve.
- A successful build may still report existing compiler and linker warnings; check the MSBuild exit code and confirm the executable was produced.
