@echo off
setlocal
pushd "%~dp0"
where cl.exe >nul 2>&1
if errorlevel 1 (
  for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%I\VC\Auxiliary\Build\vcvars64.bat"
)
where cl.exe >nul 2>&1
if errorlevel 1 (
  echo MSVC not found. Run from an x64 Native Tools Command Prompt.
  exit /b 1
)
if not exist build mkdir build
cl /nologo /D_ENFORCE_MATCHING_ALLOCATORS=0 /DHEAVEN_BRIDGE_TEST /O2 /MT /EHsc /std:c++17 /Iextern src\hair_bridge.cpp /Fe:build/particle_tests.exe /Fo:build/test.obj /link /INCREMENTAL:NO
if errorlevel 1 exit /b 1
build\particle_tests.exe
if errorlevel 1 exit /b 1
popd
endlocal
