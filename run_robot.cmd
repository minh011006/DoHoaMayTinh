@echo off
setlocal
cd /d "%~dp0"
if not exist "build\Release\robot_arm_demo.exe" (
    >&2 echo Build robot_arm_demo in Release mode first. See README.md.
    exit /b 1
)
"build\Release\robot_arm_demo.exe"
exit /b %errorlevel%
